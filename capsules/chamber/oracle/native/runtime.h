/* Command-scoped storage. Every tree, argument and formatted path dies with the process.
 * Long traces use separate, short-lived mappings. Never retain views after unmapping. */
#define _GNU_SOURCE
#include "../../../sha256/capsule.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <jansson.h>
#include <limits.h>
#include <regex.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
typedef json_t *J;
typedef const char *T;
typedef long long I;
static arena mem;
static T root, here, cap, tmp, command;
static J args, flags, chest, axes, profiles, catalog;
static int result;
static T pass = "pass", fail = "fail", open_state = "unresolved";
static _Noreturn void stop(T why) {
  fprintf(stderr, "worldline: %s\n", why);
  exit(2);
}
#define need(c, s)                                                                                           \
  do {                                                                                                       \
    if (!(c))                                                                                                \
      stop(s);                                                                                               \
  } while (0)
static void *alloc(size_t n) { return arena_take(&mem, n); }
static void keep(void *p) { (void)p; }
static char *fmt(T f, ...) __attribute__((format(printf, 1, 2)));
static char *fmt(T f, ...) {
  va_list ap, copy;
  va_start(ap, f);
  va_copy(copy, ap);
  int n = vsnprintf(NULL, 0, f, copy);
  va_end(copy);
  need(n >= 0, "formatting failed");
  char *s = alloc((size_t)n + 1);
  vsnprintf(s, n + 1, f, ap);
  va_end(ap);
  return s;
}
static char *slice(T s, size_t n) {
  char *p = alloc(n + 1);
  memcpy(p, s, n);
  p[n] = 0;
  return p;
}
static bool eq(T a, T b) { return a && b && !strcmp(a, b); }
static bool prefix(T a, T b) { return a && !strncmp(a, b, strlen(b)); }
static bool suffix(T a, T b) { return strlen(a) >= strlen(b) && eq(a + strlen(a) - strlen(b), b); }
static bool blank(T v) { return v[strspn(v, " \t\n\r")] == 0; }
static T path(T a, T b) { return fmt("%s/%s", a, b); }
static T env(T a) {
  T s = getenv(a);
  need(s && *s, fmt("set %s", a));
  return s;
}
static bool exists(T f) { return access(f, F_OK) == 0; }
static bool directory(T f) {
  struct stat s;
  return !stat(f, &s) && S_ISDIR(s.st_mode);
}
static bool regular(T f) {
  struct stat s;
  return !stat(f, &s) && S_ISREG(s.st_mode);
}
static T digest(str s) { return fmt("%s", sha256(s).hex); }
static T hash(T s) { return digest((str){s, strlen(s)}); }
static str mapped(T f) {
  int fd = open(f, O_RDONLY | O_CLOEXEC);
  struct stat st;
  need(fd >= 0 && !fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size >= 0, f);
  size_t n = (size_t)st.st_size;
  const char *p = n ? mmap(NULL, n, PROT_READ, MAP_PRIVATE, fd, 0) : "";
  need(p != MAP_FAILED && !close(fd), f);
  return (str){p, n};
}
static void release(str b) {
  if (b.n)
    need(!munmap((void *)b.p, b.n), "unmap failed");
}
static T filehash(T f) {
  str b = mapped(f);
  T s = digest(b);
  release(b);
  return s;
}
static char *readfile(T f) {
  str b = mapped(f);
  need(!memchr(b.p, 0, b.n), f);
  char *s = slice(b.p, b.n);
  release(b);
  return s;
}
static J load(T f) {
  json_error_t error;
  J v = json_load_file(f, JSON_REJECT_DUPLICATES, &error);
  if (!v)
    stop(fmt("%s:%d: %s", f, error.line, error.text));
  return v;
}
static J data(T f) { return load(path(here, f)); }
static FILE *create(T f) {
  FILE *out = fopen(f, "wx");
  need(out, fmt("cannot create %s", f));
  return out;
}
static void finish(FILE *f) { need(!ferror(f) && !fclose(f), "output failed"); }
static void publish(T f, J v) {
  FILE *out = create(f);
  need(!json_dumpf(v, out, JSON_INDENT(2) | JSON_ENSURE_ASCII), "write failed");
  fputc('\n', out);
  finish(out);
}
#define KEY(k, o)                                                                                            \
  for (J k##obj = (o); k##obj; k##obj = NULL)                                                                \
    for (void *k##it = json_object_iter(k##obj); k##it; k##it = json_object_iter_next(k##obj, k##it))        \
      for (T k = json_object_iter_key(k##it); k; k = NULL)
#define EACH(v, a)                                                                                           \
  for (J v##arr = (a); v##arr; v##arr = NULL)                                                                \
    for (size_t v##i = 0; v##i < json_array_size(v##arr); v##i++)                                            \
      for (J v = json_array_get(v##arr, v##i); v; v = NULL)
#define STRS(v, ...) for (T *v##p = (T[]){__VA_ARGS__, NULL}, v = *v##p; v; v = *++v##p)
#define get json_object_get
#define at json_array_get
#define len(a) ((int)json_array_size(a))
#define size(a) ((int)json_object_size(a))
#define same json_equal
#define N json_integer
#define B json_boolean
#define Z json_null()
#define A() json_array()
#define D() json_object()
#define clone json_copy
#define truth json_is_true
static J S_(T s) {
  J v = json_string(s);
  need(v, "invalid UTF-8");
  return v;
}
static T text(J s) {
  need(json_is_string(s), "expected string");
  return json_string_value(s);
}
static I number(J n) {
  need(json_is_integer(n), "expected integer");
  return json_integer_value(n);
}
static J field(J o, T k) {
  J v = get(o, k);
  need(v, fmt("missing %s", k));
  return v;
}
static J array(J a) {
  need(json_is_array(a), "array required");
  return a;
}
static J item(J a, int i) {
  J v = i < 0 ? NULL : at(a, i);
  need(v, "index out of range");
  return v;
}
#define s(o, k) text(field(o, k))
#define num(o, k) number(field(o, k))
#define strAt(o, k) text(item(o, k))
#define set(o, k, v) need(json_object_set((o), (k), (v)) == 0, "cannot store field")
#define add(a, v) need(json_array_append((a), (v)) == 0, "cannot append")
static J object(T key, ...) {
  J o = D();
  va_list ap;
  va_start(ap, key);
  while (key) {
    J v = va_arg(ap, J);
    set(o, key, v);
    key = va_arg(ap, T);
  }
  va_end(ap);
  return o;
}
static J list(J first, ...) {
  J a = A();
  va_list ap;
  va_start(ap, first);
  for (J v = first; v; v = va_arg(ap, J))
    add(a, v);
  va_end(ap);
  return a;
}
#define O(...) object(__VA_ARGS__, (T)NULL)
#define L(...) list(__VA_ARGS__, (J)NULL)
static int indexof(J a, J v) {
  EACH(x, a) if (same(x, v)) return (int)xi;
  return -1;
}
static bool has(J a, T k) {
  EACH(x, a) if (eq(json_string_value(x), k)) return true;
  return false;
}
static void unique(J a, J v) {
  if (indexof(a, v) < 0)
    add(a, v);
}
static J keys(J o) {
  J a = A();
  KEY(k, o) add(a, S_(k));
  return a;
}
static int cmpstr(const void *a, const void *b) { return strcmp(text(*(const J *)a), text(*(const J *)b)); }
static J sorted(J a) {
  J *v = alloc(sizeof(J) * len(a));
  EACH(x, a) v[xi] = x;
  qsort(v, len(a), sizeof(J), cmpstr);
  J out = A();
  for (int i = 0; i < len(a); i++)
    add(out, v[i]);
  return out;
}
static J split(T input, T sep) {
  J a = A();
  char *p = fmt("%s", input), *q;
  while ((q = strsep(&p, sep)))
    add(a, S_(q));
  return a;
}
static J lines(T f) {
  J a = split(readfile(f), "\n");
  if (len(a) && eq(strAt(a, len(a) - 1), ""))
    json_array_remove(a, len(a) - 1);
  return a;
}
static T join(J a, T sep) {
  size_t n = 1;
  EACH(x, a) n += strlen(text(x)) + strlen(sep);
  char *p = alloc(n), *w = p;
  *p = 0;
  EACH(x, a) {
    if (xi)
      w = stpcpy(w, sep);
    w = stpcpy(w, text(x));
  }
  return p;
}
static T replace(T in, T pattern, T r) {
  T p = in, end;
  size_t n = strlen(pattern);
  need(n, "empty pattern");
  J parts = A();
  while ((end = strstr(p, pattern))) {
    add(parts, S_(slice(p, end - p)));
    p = end + n;
  }
  add(parts, S_(p));
  return join(parts, r);
}
static T dump(J v, int opt) {
  char *p = json_dumps(v, JSON_ENCODE_ANY | JSON_ENSURE_ASCII | opt);
  need(p, "JSON encoding failed");
  for (char *q = p; *q; q++)
    if (*q == '\\') {
      q++;
      if (*q == 'u')
        for (int i = 1; i < 5; i++)
          q[i] = (char)tolower(q[i]);
    }
  return p;
}
static T canonical(J v) { return dump(v, JSON_COMPACT | JSON_SORT_KEYS); }
static T display(J v) { return json_is_string(v) ? text(v) : dump(v, JSON_COMPACT); }
static J children(T p) {
  DIR *d = opendir(p);
  need(d, p);
  J out = A();
  struct dirent *e;
  while ((e = readdir(d)))
    if (!eq(e->d_name, ".") && !eq(e->d_name, ".."))
      add(out, S_(e->d_name));
  need(!closedir(d), p);
  return sorted(out);
}
static T status(int code) { return code == 0 ? pass : code == 1 ? fail : open_state; }
static int verdict(J states) {
  if (json_is_object(states)) {
    J vals = A();
    KEY(k, states) add(vals, get(states, k));
    states = vals;
  }
  if (has(states, fail))
    return 1;
  EACH(x, states) if (!eq(text(x), pass)) return 2;
  return len(states) ? 0 : 2;
}
static J flag(T k) { return get(flags, k); }
static T opt(T k, T fallback) { return flag(k) ? strAt(flag(k), 0) : fallback; }
static I integer(T in) {
  char *e;
  errno = 0;
  I n = strtoll(in, &e, 10);
  need(!errno && *in && !*e && !isspace((unsigned char)*in), "invalid integer");
  return n;
}
static int count(T k, int fallback) {
  I n = flag(k) ? integer(opt(k, "")) : fallback;
  need(n >= INT_MIN && n <= INT_MAX, "out of range");
  return (int)n;
}
static J optional(T k) { return flag(k) ? load(opt(k, NULL)) : NULL; }
static J words(T in) {
  J a = A();
  char *p = fmt("%s", in), *q;
  while ((q = strsep(&p, " \t\r\n")))
    if (*q)
      add(a, S_(q));
  return a;
}
static int run(J argv, T dir, T input, T output, T err) {
  char **v = alloc((len(argv) + 1) * sizeof(char *));
  EACH(x, argv) v[xi] = (char *)text(x);
  v[len(argv)] = NULL;
  pid_t pid = fork();
  need(pid >= 0, "fork failed");
  if (!pid) {
    if ((dir && chdir(dir)) || (input && !freopen(input, "rb", stdin)) ||
        (output && (eq(output, "/dev/stderr") ? dup2(2, 1) < 0 : !freopen(output, "wb", stdout))) ||
        (err && !freopen(err, "wb", stderr)))
      _exit(125);
    execvp(v[0], v);
    _exit(126);
  }
  int st;
  while (waitpid(pid, &st, 0) < 0)
    need(errno == EINTR, "wait failed");
  return WIFEXITED(st) ? WEXITSTATUS(st) : 2;
}
static T scratch(T name) {
  static unsigned seq;
  return fmt("%s/%u-%s", tmp, seq++, name);
}
static T capture(J argv) {
  T out = scratch("out");
  need(run(argv, NULL, NULL, out, NULL) == 0, fmt("command failed: %s", strAt(argv, 0)));
  return readfile(out);
}
static T binary(T name) {
  T p = path(tmp, name);
  if (access(p, X_OK))
    need(!run(L(S_(path(cap, "capc")), S_("build"), S_(path(path(root, "capsules"), name)), S_(p)), NULL,
              NULL, "/dev/null", NULL),
         "build failed");
  return p;
}
static void copy_file(T file, T dest) {
  str bytes = mapped(file);
  FILE *out = create(dest);
  need(fwrite(bytes.p, 1, bytes.n, out) == bytes.n, dest);
  finish(out);
  release(bytes);
}
