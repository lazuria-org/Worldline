#include "capsule.h"

static int32_t bits(java_random *r, int n) {
  r->state = (r->state * 0x5DEECE66D + 0xB) & (((uint64_t)1 << 48) - 1);
  return (int32_t)(uint32_t)(r->state >> (48 - n));
}

java_random random_from(int64_t seed) { return (java_random){((uint64_t)seed ^ 0x5DEECE66D) & (((uint64_t)1 << 48) - 1)}; }

/* What 31 drawn bits are worth below `n`, or -1 when they are of the last, shorter, stretch and must be drawn again. */
static int32_t below(uint32_t drawn, uint32_t n) {
  if ((n & (n - 1)) == 0) return (int32_t)(((uint64_t)n * drawn) >> 31);
  const uint32_t in = drawn % n;
  return drawn - in + (n - 1) < 0x80000000u ? (int32_t)in : -1;
}

int32_t random_int(java_random *r, int32_t bound) {
  for (;;) {
    const int32_t v = below((uint32_t)bits(r, 31), (uint32_t)bound);
    if (v >= 0) return v;
  }
}

int64_t random_long(java_random *r) {
  const uint64_t high = (uint64_t)(int64_t)bits(r, 32) << 32;
  return (int64_t)(high + (uint64_t)(int64_t)bits(r, 32));
}

float random_float(java_random *r) { return (float)bits(r, 24) / (float)(1 << 24); }

double random_double(java_random *r) {
  const int64_t high = (int64_t)bits(r, 26) << 27;
  return (double)(high + bits(r, 27)) / (double)((int64_t)1 << 53);
}
