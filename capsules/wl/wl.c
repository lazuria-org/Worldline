#define _GNU_SOURCE
#include "../diff/capsule.h"
#include "../file/capsule.h"
#include "../sealed/capsule.h"
#include <dirent.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <unistd.h>

enum { THREADS = 16 };
typedef struct { const char *name, *why; seal said; } job;
typedef struct { const char *evidence, *traces; job *jobs; int count; atomic_int next; } run;

static file open_named(const char *folder, const char *name, const char *suffix) {
  char path[4096];
  snprintf(path, sizeof path, "%s/%s%s", folder, name, suffix);
  return file_map(path);
}

static void judge(const run *r, job *j) {
  const file script = open_named(r->evidence, j->name, ".script"), frozen = open_named(r->evidence, j->name, ".sha256"), trace = open_named(r->traces, j->name, ".trace");
  if (!script.ok || !frozen.ok) j->why = "its script or its frozen hash cannot be read";
  else if (!trace.ok) j->why = "no trace: this case was not run";
  else j->said = sealed(script.text, frozen.text, trace.text, &j->why);
  file_unmap(script), file_unmap(frozen), file_unmap(trace);
}

static void *worker(void *all) {
  run *r = all;
  for (int i; (i = atomic_fetch_add(&r->next, 1)) < r->count;) judge(r, &r->jobs[i]);
  return NULL;
}

static int is_script(const struct dirent *e) {
  const char *dot = strrchr(e->d_name, '.');
  return dot && !strcmp(dot, ".script");
}

#ifdef _WIN32
#include "platform.h"
#endif
static int verify(const char *evidence, const char *traces) {
  static const char *const MARK[] = {"?", "+", "x"};
  struct dirent **e;
  pthread_t t[THREADS];
  int said[3] = {0};
#ifdef _WIN32
#define LIST_SCRIPTS(folder, list) script_entries(folder, list)
#else
#define LIST_SCRIPTS(folder, list) scandir(folder, list, is_script, alphasort)
#endif
  const int n = LIST_SCRIPTS(evidence, &e);
  if (n <= 0) die("no .script in %s", evidence);
  arena memory = arena_new((size_t)n * sizeof(job));
  run r = {.evidence = evidence, .traces = traces, .jobs = arena_take(&memory, (size_t)n * sizeof(job)), .count = n};
  for (int i = 0; i < n; i++) *strrchr(e[i]->d_name, '.') = 0, r.jobs[i] = (job){.name = e[i]->d_name};
  for (int i = 0; i < THREADS; i++) if (pthread_create(&t[i], NULL, worker, &r)) die("cannot start a thread");
  for (int i = 0; i < THREADS; i++) pthread_join(t[i], NULL);
  for (int i = 0; i < n; i++) {
    const job *j = &r.jobs[i];
    said[j->said]++;
    if (j->why) printf("%s %-40s %s\n", MARK[j->said], j->name, j->why);
  }
  printf("%d of %d cases match, %d differ, %d never judged\n", said[SEAL_MATCHES], n, said[SEAL_DIFFERS], said[SEAL_UNRESOLVED]);
  return said[SEAL_DIFFERS] ? 1 : said[SEAL_UNRESOLVED] ? 4 : 0;
}

static int compare(const char *expected, const char *actual) {
  const file x = file_map(expected), y = file_map(actual);
  if (!x.ok || !y.ok) die("cannot read %s", x.ok ? actual : expected);
  if (!str_starts(x.text, S("lockstep-trace "))) die("%s is not a lockstep trace, the only kind supported so far", expected);
  arena a = arena_new((size_t)1 << 36);
  bool same;
  const str r = diff(&a, (str){expected, strlen(expected)}, x.text, (str){actual, strlen(actual)}, y.text, &same);
  printf("WORLDLINE_PLAYTEST_DIFF=%s\n%.*s", same ? "MATCH" : "DIVERGED", STR_ARG(r));
  return same ? 0 : 3;
}

#ifdef _WIN32
#include "../base/platform.h"
#endif
int main(int argc, char **argv) {
#ifdef _WIN32
  binary_output();
#endif
  int code = 2;
  if (argc == 4 && !strcmp(argv[1], "diff")) code = compare(argv[2], argv[3]);
  else if (argc == 4 && !strcmp(argv[1], "verify")) code = verify(argv[2], argv[3]);
  else fputs("usage: wl diff EXPECTED ACTUAL | wl verify EVIDENCE TRACES\n", stderr);
  return fflush(stdout) ? 2 : code;
}
