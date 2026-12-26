/* Judge of `climate`. The official server's own code gives the answers. A situation is a seed, a chunk, and how many
 * columns wide. */
#include "capsule.h"
#include <capsule_c/judge.h>

static size_t answer(cap_fn make, const char *s, size_t n, char *out, size_t room) {
  climate c;
  weather w;
  str t = {s, n};
  ((void (*)(climate *, int64_t))make)(&c, str_number(&t));
  const int x = (int)(str_number(&t) % 1000000), z = (int)(str_number(&t) % 1000000), side = 1 + (int)((str_number(&t) % 16 + 16) % 16), all = side * side;
  ((void (*)(const climate *, int, int, int, weather *))cap_symbol("climate_area"))(&c, x * 16, z * 16, side, &w);
  double *to = (double *)(void *)out;
  for (int i = 0; i < all; i++) to[i] = w.warm[i], to[all + i] = w.wet[i], to[2 * all + i] = w.is[i];
  return (void)room, (size_t)all * 24;
}

static void work(cap_fn make) {
  static climate c;
  static weather w;
  if (!c.warmth->x) ((void (*)(climate *, int64_t))make)(&c, 1);
  ((void (*)(const climate *, int, int, int, weather *))cap_symbol("climate_area"))(&c, 160, -80, 16, &w);
}

static const char *const START[] = {"17320110707 0 0 15", "1 40 -90 15", "-7 900 900 0", "7919 -163 247 15", "15838 -126 194 15", "23757 -89 141 15", "31676 -52 88 15", "39595 -15 35 15", "47514 22 -18 15", "55433 59 -71 15", "63352 96 -124 15", "71271 133 -177 15", "79190 170 -230 15", "87109 207 -283 15", NULL};
static const cap_judge JUDGE = {.symbol = "climate_make", .work = work, .units = 1, .answer = answer, .start = START};
const cap_judge *capsule_judge(void) { return &JUDGE; }
