/* Judge of `diff`. Worldline 2 gave the answers in cases.bin and echo.bin. A situation is the expected trace, a NUL and
 * the actual one. */
#include "capsule.h"
#include <capsule_c/judge.h>
#include <stdio.h>

typedef str (*diff_fn)(arena *, str, str, str, str, bool *);
enum { ROOM = 1 << 16, WORK = 1 << 20, ENTITY = 25 };

static size_t answer(cap_fn subject, const char *s, size_t n, char *out, size_t room) {
  static char *fence, *memory;
  if (!fence) fence = cap_fence(ROOM), memory = cap_fence(1 << 22) - (1 << 22);
  const char *cut = memchr(s, 0, n);
  const size_t first = cut ? (size_t)(cut - s) : n;
  arena a = {memory, 0, 1 << 22};
  bool matched = false;
  memcpy(fence - first, s, first);
  const str r = ((diff_fn)subject)(&a, S("left"), (str){fence - first, first}, S("right"), cut ? (str){cut + 1, n - first - 1} : S(""), &matched);
  if (matched != (r.n > 49 && !memcmp(r.p + 49, "MATCH", 5))) return (size_t)snprintf(out, room, "right report, wrong answer");
  memcpy(out, r.p, r.n < room ? r.n : room);
  return r.n < room ? r.n : room;
}

/* A trace of entities, and the same with another value in every line from `from` on. Returns its length. */
static size_t trace(char *x, char *y, size_t size, size_t from) {
  size_t n = (size_t)snprintf(x, size, "lockstep-trace 1\nt 1 time=0\n");
  memcpy(y, x, n);
  for (; n + ENTITY <= size; n += ENTITY) memcpy(x + n, "e 7 Item 0 0 0 0 0 rng=1\n", ENTITY), memcpy(y + n, n < from ? x + n : "e 7 Item 0 0 0 0 0 rng=2\n", ENTITY);
  return n;
}

static void work(cap_fn subject) { /* long traces that part in their last line */
  static char x[WORK], y[WORK];
  static size_t n;
  static arena a;
  bool matched;
  if (!n) n = trace(x, y, WORK, WORK - 2 * ENTITY), a = arena_new(1 << 22);
  a.used = 0, ((diff_fn)subject)(&a, S("left"), (str){x, n}, S("right"), (str){y, n}, &matched);
}

static void starve(cap_fn subject, int step) { /* the longest report there is, in 0 bytes, then 16, 64, 144... */
  static char x[1100], y[1100];
  const size_t n = trace(x, y, sizeof x, 0), room = (size_t)step * (size_t)step * 16;
  bool matched;
  arena a = {cap_fence(room) - room, 0, room};
  ((diff_fn)subject)(&a, S("left"), (str){x, n}, S("right"), (str){y, n}, &matched);
}

static const cap_judge JUDGE = {.symbol = "diff", .work = work, .units = 1, .starve = starve, .steps = 56, .answer = answer};
const cap_judge *capsule_judge(void) { return &JUDGE; }
