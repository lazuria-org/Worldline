/* Judge of `java_random`. The official server's own code gives the answers. A situation is a seed and then draws: n above 0 is a
 * whole number below n, 0 a long, and below 0 a float when even and a double when odd. */
#include "capsule.h"
#include <stdio.h>
#include <capsule_c/judge.h>

static size_t answer(cap_fn from, const char *s, size_t n, char *out, size_t room) {
  str t = {s, n};
  size_t at = 0;
  java_random r = ((java_random (*)(int64_t))from)(str_number(&t));
  for (int i = 1; i < 24; i++) {
    const int32_t bound = (int32_t)(str_number(&t) % 2147483648);
    if (bound > 0) at += (size_t)snprintf(out + at, room - at, "%d ", ((int32_t (*)(java_random *, int32_t))cap_symbol("random_int"))(&r, bound));
    else if (bound == 0) at += (size_t)snprintf(out + at, room - at, "%lld ", (long long)((int64_t (*)(java_random *))cap_symbol("random_long"))(&r));
    else if (bound % 2 == 0) {
      const union { float f; int32_t i; } v = {((float (*)(java_random *))cap_symbol("random_float"))(&r)};
      at += (size_t)snprintf(out + at, room - at, "%d ", v.i);
    } else {
      const union { double d; int64_t i; } v = {((double (*)(java_random *))cap_symbol("random_double"))(&r)};
      at += (size_t)snprintf(out + at, room - at, "%lld ", (long long)v.i);
    }
  }
  return at;
}

static void work(cap_fn from) {
  java_random r = ((java_random (*)(int64_t))from)(1);
  int32_t (*const next)(java_random *, int32_t) = (int32_t (*)(java_random *, int32_t))cap_symbol("random_int");
  for (int i = 0; i < 100000; i++) next(&r, 100);
}

static const char *const START[] = {"17320110707 16 0 -1 -2 10 1073741825 2147483647 1 3", "-1 5 5 5 1610612737 1610612737 1610612737 0 0 -1 -1", "0 0 0 0", NULL};
static const cap_judge JUDGE = {.symbol = "random_from", .work = work, .units = 1, .answer = answer, .start = START};
const cap_judge *capsule_judge(void) { return &JUDGE; }
