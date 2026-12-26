/* Judge of `base`. */
#include "capsule.h"
#include <capsule_c/judge.h>
#include <stdio.h>

typedef void *(*take_fn)(arena *, size_t);
typedef char *(*more_fn)(arena *, size_t);
typedef str (*str_fn)(arena *, const char *, ...);
#define NO(...) return snprintf(why, size, __VA_ARGS__), CAP_FAIL

static cap_verdict pieces(cap_fn take, char *why, size_t size) {
  for (size_t room = 0; room < 200; room++) {
    char *end = cap_fence(room);
    arena a = {end - room, 0, room};
    char *last = a.base;
    for (size_t n = 0; ; n = n * 2 + 1) {
      const size_t at = (((size_t)(last - a.base)) + 15) / 16 * 16;
      if (at + 16 + n > room) break; /* 16: a sanitizer leaves a gap */
      char *p = ((take_fn)take)(&a, n);
      if (p < last || p + n > end || (size_t)(p - a.base) % 16) NO("room %zu: a piece of %zu bytes is at %td", room, n, p - a.base);
      if (a.used != (size_t)(p + n - a.base)) NO("room %zu: %zu bytes used after a piece that ends at %td", room, a.used, p + n - a.base);
      memset(p, 1, n), last = p + n;
    }
  }
  arena exact = {cap_fence(64) - 64, 0, 64};
  if (((take_fn)take)(&exact, 64) != exact.base) NO("a piece as large as the arena is not at its start");
  if (((more_fn)cap_symbol("arena_more"))(&exact, 0) != exact.base + 64) NO("nothing more does not fit in a full arena");
  return snprintf(why, size, "every piece aligned, apart and inside, in 200 arenas"), CAP_PASS;
}

static cap_verdict growing(cap_fn take, char *why, size_t size) {
  const more_fn more = (more_fn)cap_symbol("arena_more");
  arena a = {cap_fence(100) - 100, 0, 100};
  char *first = ((take_fn)take)(&a, 3);
  for (size_t n = 3; n < 100; n++) if (more(&a, 1) != first + n) NO("byte %zu is not after the last one", n);
  if (a.used != 100) NO("%zu bytes used of 100", a.used);
  return snprintf(why, size, "a text grows to the last byte"), CAP_PASS;
}

static cap_verdict texts(cap_fn take, char *why, size_t size) {
  (void)take;
  arena a = ((arena(*)(size_t))cap_symbol("arena_new"))(1 << 20);
  const str s = ((str_fn)cap_symbol("arena_str"))(&a, "%d-%.*s", 42, 3, "abcdef"), none = ((str_fn)cap_symbol("arena_str"))(&a, "%s", "");
  if (a.size != 1 << 20 || (size_t)(s.p - a.base) > 16 || !str_eq(s, S("42-abc")) || none.n || s.p[s.n]) NO("a formatted text is wrong");
  if (str_eq(S("ab"), S("ac")) || str_eq(S("a"), S("ab")) || !str_eq(S(""), S("")) || !str_starts(S("ab"), S("a")) || str_starts(S("a"), S("ab")) || str_starts(S("ba"), S("a")) || !str_starts(S("a"), S("a"))) NO("two texts are compared wrong");
  str n = S("a-12b7 - 3 18446744073709551615");
  if (str_number(&n) != -12 || str_number(&n) != 7 || str_number(&n) != 3 || str_number(&n) != -1 || n.n || str_number(&n)) NO("a number is read wrong");
  return snprintf(why, size, "formatted and compared"), CAP_PASS;
}

static void starve(cap_fn take, int step) {
  arena a = {cap_fence(64) - 64, 0, 64};
  if (step == 0) ((take_fn)take)(&a, 64);
  if (step == 1) memset(((take_fn)take)(&a, 65), 1, 65);
  if (step == 2) memset(((take_fn)take)(&a, SIZE_MAX - 3), 1, 65);
  if (step == 3) memset(((more_fn)cap_symbol("arena_more"))(&a, 65), 1, 65);
  if (step == 4) a.used = 60, memset(((take_fn)take)(&a, 1), 1, 1);
  if (step == 5) ((arena(*)(size_t))cap_symbol("arena_new"))(SIZE_MAX / 2).base[0] = 1;
  if (step == 6) a.used = 60, ((str_fn)cap_symbol("arena_str"))(&a, "%s", "12345");
}

/* One batch resembles short records interleaved with copies of larger fields. */
static void work(cap_fn subject) {
  _Alignas(16) static char bytes[128 * 1024];
  arena memory = {bytes, 0, sizeof bytes};
  static const size_t sizes[] = {1, 15, 16, 17, 64, 255, 1024, 7};
  for (size_t i = 0; i < 512; i++)
    *(volatile char *)((take_fn)subject)(&memory, sizes[i % 8]) = (char)(i % 128);
}

static const cap_check CHECKS[] = {{"memory/pieces", "Compared", pieces}, {"memory/grows", "Compared", growing}, {"text/right", "Compared", texts}};
static const cap_judge JUDGE = {.symbol = "arena_take", .checks = CHECKS, .count = 3, .starve = starve, .steps = 7, .work = work, .units = 1};
const cap_judge *capsule_judge(void) { return &JUDGE; }
