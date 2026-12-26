/* Judge of `noise`. The official server's own code gives the answers. A situation is a seed, how many
 * octaves, how high, x, z, and how fine. */
#include "capsule.h"
#include <capsule_c/judge.h>

static int64_t within(int64_t v, int64_t n) { return ((v % n) + n) % n; }

static size_t answer(cap_fn make, const char *s, size_t n, char *out, size_t room) {
  octave o[16];
  double field[5 * 17 * 5 + 16];
  str t = {s, n};
  const int64_t seed = str_number(&t), count = str_number(&t), high = str_number(&t), x = str_number(&t) % 1000000, z = str_number(&t) % 1000000;
  const double step = 684.412 / (double)(1 + within(str_number(&t), 160));
  const lattice g = {{(double)(x * 4), 10.0, (double)(z * 4)}, {step, step, step}, {5, 1 + (int)within(high, 17), 5}};
  const size_t solid = (size_t)(25 * g.size[1]);
  java_random r = random_from(seed), again = r;
  ((void (*)(octave *, int, java_random *))make)(o, 1 + (int)within(count, 16), &r);
  ((void (*)(const octave *, int, const lattice *, double *))cap_symbol("noise_field"))(o, 1 + (int)within(count, 16), &g, field);
  ((void (*)(octave *, int, java_random *))make)(o, 1 + (int)within(count, 4), &again);
  ((void (*)(const octave *, int, double, double, int, double, double, double *))cap_symbol("noise_flat"))(o, 1 + (int)within(count, 4), (double)(x * 16), (double)(z * 16), 4, step / 1000, 1.0 / (double)(1 + within(high, 4)), field + solid);
  (void)room, memcpy(out, field, (solid + 16) * 8);
  return (solid + 16) * 8;
}

static void work(cap_fn make) {
  static octave o[16];
  static double field[5 * 17 * 5];
  java_random r = random_from(1);
  if (!o->x) ((void (*)(octave *, int, java_random *))make)(o, 16, &r);
  ((void (*)(const octave *, int, const lattice *, double *))cap_symbol("noise_field"))(o, 16, &(lattice){{40, 0, -80}, {684.412, 684.412, 684.412}, {5, 17, 5}}, field);
}

static const char *const START[] = {"17320110707 15 16 3 -4 0", "1 7 0 0 0 159", "-5 3 1 999999 -999999 80", "9 0 5 -1 1 12", NULL};
static const cap_judge JUDGE = {.symbol = "noise_make", .work = work, .units = 1, .answer = answer, .start = START};
const cap_judge *capsule_judge(void) { return &JUDGE; }
