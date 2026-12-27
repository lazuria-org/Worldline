#include "../file/capsule.h"
#include "../sha256/capsule.h"
#include <stdio.h>
#include <stdlib.h>

enum { LIMIT = 65536 };
typedef struct { str question, expected, observed; } row;

static str mapped(const char *name) {
  file f = file_map(name);
  if (!f.ok || !f.text.n) die("missing or empty input %s", name);
  return f.text;
}

static int order(const void *left, const void *right) {
  return memcmp(left, right, sizeof(sha256_hex));
}

/* Historical questions can contain tabs, carriage returns and even zero bytes. */
static unsigned nibble(char c) {
  if (c >= '0' && c <= '9') return (unsigned)(c - '0');
  if (c >= 'a' && c <= 'f') return (unsigned)(c - 'a') + 10;
  die("invalid hex request");
}

static str decode(arena *memory, str field) {
  if (field.p[0] != '@') return field;
  if (!(field.n & 1)) die("odd hex request");
  const size_t n = field.n / 2;
  char *data = arena_take(memory, n);
  for (size_t i = 0; i < n; i++)
    data[i] = (char)(nibble(field.p[2 * i + 1]) * 16 + nibble(field.p[2 * i + 2]));
  return (str){data, n};
}

static size_t load(arena *memory, str text, row *rows, sha256_hex *keys) {
  size_t n = 0;
  while (text.n) {
    const char *end = memchr(text.p, '\n', text.n);
    if (n == LIMIT || !end || end - text.p < 66 || end[-65] != '\t') die("invalid replay table");
    const size_t len = (size_t)(end - text.p) - 65;
    if (len > 65535) die("request too long");
    for (size_t i = 0; i < len; i++)
      if (text.p[i] < ' ' || text.p[i] > '~') die("invalid request");
    for (const char *p = end - 64; p < end; p++)
      if (!(*p >= '0' && *p <= '9') && !(*p >= 'a' && *p <= 'f')) die("invalid digest");
    rows[n].question = decode(memory, (str){text.p, len});
    keys[n] = sha256(rows[n].question);
    rows[n].expected = (str){end - 64, 64};
    n++;
    text = (str){end + 1, text.n - len - 66};
  }
  qsort(keys, n, sizeof *keys, order);
  for (size_t i = 1; i < n; i++)
    if (!order(&keys[i - 1], &keys[i])) die("duplicate request");
  return n;
}

static void emit(str s) {
  unsigned char header[4];
  for (unsigned i = 0; i < 4; i++) header[i] = (unsigned char)(s.n >> (8 * i));
  fwrite(header, 1, 4, stdout);
  fwrite(s.p, 1, s.n, stdout);
}

static str take(str *stream) {
  if (stream->n < 4) die("missing frame");
  size_t len = 0;
  for (unsigned i = 0; i < 4; i++) len |= (size_t)(unsigned char)stream->p[i] << (8 * i);
  if (!len || len > stream->n - 4) die("empty or truncated frame");
  const char *start = stream->p + 4;
  *stream = (str){start + len, stream->n - 4 - len};
  return (str){start, len};
}

static int check(row *rows, size_t n, const char *id, str a, str b) {
  const str identity = {id, strlen(id)};
  if (!str_eq(take(&a), identity) || !str_eq(take(&b), identity)) die("wrong oracle identity");
  for (size_t i = 0; i < n; i++) rows[i].observed = take(&a);
  size_t differences = 0, first = n;
  for (size_t i = 0; i < n; i++) {
    const row r = rows[n - 1 - i];
    if (!str_eq(r.observed, take(&b))) die("order-dependent response at row %zu", n - i);
    const sha256_hex hash = sha256(r.observed);
    if (memcmp(r.expected.p, hash.hex, 64)) {
      first = n - i;
      differences++;
    }
  }
  if (a.n || b.n) die("extra frames");
  printf("{\"questions\":%zu,\"runs\":2,\"matched\":%zu,\"different\":%zu", n, n - differences, differences);
  if (differences) printf(",\"first_row\":%zu", first);
  printf(",\"verdict\":\"%s\"}\n", differences ? "fail" : "pass");
  return differences ? 1 : 0;
}

#ifdef _WIN32
#include "../base/platform.h"
#endif
int main(int argc, char **argv) {
#ifdef _WIN32
  binary_output();
#endif
  const bool reverse = argc == 3 && !strcmp(argv[1], "reverse");
  const bool judge = argc == 6 && !strcmp(argv[1], "check");
  if (!judge && !reverse && !(argc == 3 && !strcmp(argv[1], "forward"))) die("invalid replay arguments");
  arena memory = arena_new((size_t)32 << 20);
  row *rows = arena_take(&memory, LIMIT * sizeof *rows);
  size_t n = load(&memory, mapped(argv[2]), rows, arena_take(&memory, LIMIT * sizeof(sha256_hex)));
  int code = 0;
  if (judge) code = check(rows, n, argv[3], mapped(argv[4]), mapped(argv[5]));
  else for (size_t i = 0; i < n; i++) emit(rows[reverse ? n - i - 1 : i].question);
  return fflush(stdout) || ferror(stdout) ? 2 : code;
}
