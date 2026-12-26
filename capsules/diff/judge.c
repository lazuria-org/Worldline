/* Judge of `diff`. Locked. The answers in cases.bin were written by Worldline 2 (tests/oracle.sh). */
#include "capsule.h"
#include "../../include/capsule.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>

typedef str (*diff_fn)(arena *, str, str, str, str, bool *);
enum { ROOM = 1 << 22, WORK = 1 << 20 };
static file cases;
static char *end_of[2]; /* the page after each of these faults */
static char work_x[WORK], work_y[WORK];
static size_t work_n;

static char *fence(void) {
  char *m = mmap(NULL, ROOM + 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (m == MAP_FAILED || mprotect(m + ROOM, 4096, PROT_NONE)) abort();
  return m + ROOM;
}

static str take(size_t *at) {
  uint32_t n;
  memcpy(&n, cases.text.p + *at, 4);
  const str s = {cases.text.p + *at + 4, n};
  *at += 4 + (size_t)n;
  return s;
}

static str against_the_fence(int side, str s) {
  if (s.n > ROOM) abort();
  if (s.n) memcpy(end_of[side] - s.n, s.p, s.n);
  return (str){end_of[side] - s.n, s.n};
}

static cap_verdict same_as_worldline_2(cap_fn subject, char *why, size_t size) {
  arena a = arena_new(1 << 26);
  int n = 0;
  if (!cases.ok || !cases.text.n) return snprintf(why, size, "no cases.bin"), CAP_UNRESOLVED;
  for (size_t at = 0; at < cases.text.n; n++, a.used = 0) {
    bool matched = false;
    const str x = against_the_fence(0, take(&at)), y = against_the_fence(1, take(&at)), want = take(&at);
    const str got = ((diff_fn)subject)(&a, S("left"), x, S("right"), y, &matched);
    size_t i = 0;
    while (i < want.n && i < got.n && want.p[i] == got.p[i]) i++;
    if (i < want.n || i < got.n) return snprintf(why, size, "case %d: the reports part at byte %zu of %zu", n, i, want.n), CAP_FAIL;
    if (matched != (memcmp(want.p + 49, "MATCH", 5) == 0)) return snprintf(why, size, "case %d: right report, wrong answer", n), CAP_FAIL;
  }
  arena_free(&a);
  return snprintf(why, size, "%d damaged pairs, same reports", n), CAP_PASS;
}

static void work(cap_fn subject) { /* a long trace whose last tenth has one wrong byte */
  arena a = arena_new(1 << 24);
  bool matched;
  ((diff_fn)subject)(&a, S("left"), (str){work_x, work_n}, S("right"), (str){work_y, work_n}, &matched);
  arena_free(&a);
}

static void starve(cap_fn subject, int step) { /* the longest report there is, in 0 bytes, then 16, 64, 144... */
  static const char x[] = "lockstep-trace 1\nt 1 time=0\n", y[] = "lockstep-trace 1\nt 1 time=1\n";
  static char many_x[4096], many_y[4096];
  size_t n = 0;
  bool matched;
  memcpy(many_x, x, sizeof x), memcpy(many_y, y, sizeof y), n = sizeof x - 1;
  for (int i = 0; i < 40; i++, n += 25) memcpy(many_x + n, "e 7 Item 0 0 0 0 0 rng=1\n", 25), memcpy(many_y + n, "e 7 Item 0 0 0 0 0 rng=2\n", 25);
  arena a = {end_of[0] - (size_t)step * (size_t)step * 16, 0, (size_t)step * (size_t)step * 16};
  ((diff_fn)subject)(&a, S("left"), (str){many_x, n}, S("right"), (str){many_y, n}, &matched);
}

static const cap_check CHECKS[] = {{"equivalence/worldline-2", "Compared", same_as_worldline_2}};
static const cap_judge JUDGE = {.symbol = "diff", .checks = CHECKS, .count = 1, .work = work, .units = 1, .starve = starve, .steps = 56};

const cap_judge *capsule_judge(void) {
  char path[600];
  snprintf(path, sizeof path, "%.*s/cases.bin", (int)(strrchr(__FILE__, '/') - __FILE__), __FILE__);
  cases = file_map(path), end_of[0] = fence(), end_of[1] = fence();
  for (size_t at = 0; at < cases.text.n && work_n < WORK;) {
    const str x = take(&at), y = take(&at), want = take(&at);
    (void)y, (void)want;
    if (x.n < 200 || memchr(x.p, '\r', x.n)) continue;
    const size_t n = x.n < WORK - work_n ? x.n : WORK - work_n;
    memcpy(work_x + work_n, x.p, n), work_n += n;
  }
  memcpy(work_y, work_x, work_n);
  if (work_n) work_y[work_n / 10 * 9] ^= 1;
  return &JUDGE;
}
