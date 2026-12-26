/* wl: Worldline 3.
 *   wl diff EXPECTED ACTUAL         where two lockstep traces part (worldline-diff 2)
 *   wl verify EVIDENCE TRACES       every frozen case of a folder against the traces of another
 * Exit codes: 0 holds, 1 does not, 2 could not run, 3 the traces differ, 4 something was never judged. */
#define _GNU_SOURCE
#include "../capsules/diff/capsule.h"
#include "../capsules/sha256/capsule.h"
#include "../capsules/whole/capsule.h"
#include <dirent.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

enum { MAX_THREADS = 64, PATH = 1024 };
typedef enum { UNRESOLVED, MATCHES, DIFFERS } verdict;
typedef struct { char *name; verdict v; const char *why; size_t bytes; } job;

static const char *evidence, *traces;
static job *jobs;
static int job_count;
static atomic_int next_job;

static file open_named(const char *dir, const char *name, const char *suffix) {
  char path[PATH];
  if (snprintf(path, sizeof path, "%s/%s%s", dir, name, suffix) >= (int)sizeof path) return (file){0};
  return file_map(path);
}

static void judge(job *j) {
  const file script = open_named(evidence, j->name, ".script"), frozen = open_named(evidence, j->name, ".sha256"), trace = open_named(traces, j->name, ".trace");
  str made_by;
  j->bytes = trace.text.n, j->v = DIFFERS;
  if (!script.ok || !frozen.ok || frozen.text.n < 64) j->v = UNRESOLVED, j->why = "no readable script or frozen hash";
  else if (!trace.ok) j->v = UNRESOLVED, j->why = "no trace: this case was not run";
  else if ((j->why = whole(trace.text, &made_by))) {}
  else if (!str_eq(made_by, (str){sha256(script.text).hex, 64})) j->why = "the trace comes from another script";
  else if (memcmp(sha256(trace.text).hex, frozen.text.p, 64)) j->why = "the trace is not the frozen one";
  else j->v = MATCHES;
  file_unmap(script), file_unmap(frozen), file_unmap(trace);
}

static void *worker(void *unused) {
  (void)unused;
  for (int i; (i = atomic_fetch_add(&next_job, 1)) < job_count;) judge(&jobs[i]);
  return NULL;
}

static int is_script(const struct dirent *e) {
  const size_t n = strlen(e->d_name);
  return n > 7 && !strcmp(e->d_name + n - 7, ".script");
}

static int verify(void) {
  struct dirent **e;
  struct timespec a, b;
  pthread_t t[MAX_THREADS];
  int count[3] = {0}, n = scandir(evidence, &e, is_script, alphasort), threads = (int)sysconf(_SC_NPROCESSORS_ONLN), started = 0;
  size_t bytes = 0;
  if (n < 0) die("cannot read %s", evidence);
  if (n == 0) die("no .script in %s", evidence);
  arena memory = arena_new((size_t)n * sizeof *jobs + 64);
  jobs = arena_take(&memory, (size_t)n * sizeof *jobs), job_count = n;
  for (int i = 0; i < n; i++) e[i]->d_name[strlen(e[i]->d_name) - 7] = 0, jobs[i] = (job){.name = e[i]->d_name};
  clock_gettime(CLOCK_MONOTONIC, &a);
  if (threads > MAX_THREADS) threads = MAX_THREADS;
  while (started < threads - 1 && started < n - 1 && !pthread_create(&t[started], NULL, worker, NULL)) started++;
  worker(NULL);
  for (int i = 0; i < started; i++) pthread_join(t[i], NULL);
  clock_gettime(CLOCK_MONOTONIC, &b);
  for (int i = 0; i < n; i++) {
    count[jobs[i].v]++, bytes += jobs[i].bytes;
    if (jobs[i].v != MATCHES) printf("%s %-40s %s\n", jobs[i].v == DIFFERS ? "x" : "?", jobs[i].name, jobs[i].why);
  }
  printf("%d of %d cases match, %d differ, %d never judged: %.0f MB in %.1f ms\n", count[MATCHES], n, count[DIFFERS], count[UNRESOLVED],
         (double)bytes / 1e6, (double)(b.tv_sec - a.tv_sec) * 1e3 + (double)(b.tv_nsec - a.tv_nsec) / 1e6);
  return count[DIFFERS] ? 1 : count[UNRESOLVED] ? 4 : 0;
}

static int compare(const char *expected, const char *actual) {
  const file x = file_map(expected), y = file_map(actual);
  if (!x.ok || !y.ok) die("cannot read %s", x.ok ? actual : expected);
  if (str_starts(x.text, S("probe-trace ")) || str_starts(x.text, S("v2|seed="))) die("this kind of trace is not supported yet");
  arena a = arena_new((size_t)1 << 36);
  bool same;
  const str r = diff(&a, (str){expected, strlen(expected)}, x.text, (str){actual, strlen(actual)}, y.text, &same);
  printf("WORLDLINE_PLAYTEST_DIFF=%s\n", same ? "MATCH" : "DIVERGED");
  fwrite(r.p, 1, r.n, stdout);
  return fflush(stdout) || ferror(stdout) ? 2 : same ? 0 : 3;
}

int main(int argc, char **argv) {
  if (argc == 4 && !strcmp(argv[1], "diff")) return compare(argv[2], argv[3]);
  if (argc == 4 && !strcmp(argv[1], "verify")) return evidence = argv[2], traces = argv[3], verify();
  fprintf(stderr, "usage: wl diff EXPECTED ACTUAL | wl verify EVIDENCE TRACES\n");
  return 2;
}
