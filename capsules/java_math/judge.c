/* Judge of `java_math`. The official server's own code gives the answers. A situation is thousandths, each used as an angle
 * and as a number to round down. The smallest one stands for what is not a number. */
#include "capsule.h"
#include <capsule_c/judge.h>
#include <math.h>

static size_t answer(cap_fn make, const char *s, size_t n, char *out, size_t room) {
  static sines all;
  str t = {s, n};
  (void)room, ((void (*)(sines *))make)(&all);
  for (int i = 0; i < 24; i++) {
    const int64_t n0 = str_number(&t);
    const double v = n0 == INT64_MIN ? (double)NAN : (double)n0 / 1000.0;
    const float a = ((float (*)(const sines *, float))cap_symbol("sine"))(&all, (float)v), b = ((float (*)(const sines *, float))cap_symbol("cosine"))(&all, (float)v);
    const int32_t c = ((int32_t (*)(double))cap_symbol("floor_int"))(v);
    memcpy(out + i * 12, &a, 4), memcpy(out + i * 12 + 4, &b, 4), memcpy(out + i * 12 + 8, &c, 4);
  }
  return 24 * 12;
}

static void work(cap_fn make) {
  static sines all;
  ((void (*)(sines *))make)(&all);
}

static const char *const START[] = {"-9223372036854775808 5", "0 1570 1571 3141 3142 -3141 6283 -1 1000 -1000 1500 -1500 999999999999999 -999999999999999 2147483647000 2147483648000 -2147483648000 -2147483648001 205887", NULL};
static const cap_judge JUDGE = {.symbol = "sines_make", .work = work, .units = 1, .answer = answer, .start = START};
const cap_judge *capsule_judge(void) { return &JUDGE; }
