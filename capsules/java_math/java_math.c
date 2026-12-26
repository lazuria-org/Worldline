#include "capsule.h"
#include <math.h>

void sines_make(sines *s) {
  for (int i = 0; i < 65536; i++) s->of[i] = (float)sin((double)i * 3.141592653589793 * 2.0 / 65536.0);
}

int32_t java_int(double v) {
  if (v > -2147483649.0 && v < 2147483648.0) return (int32_t)v;
  return v != v ? 0 : v > 0.0 ? INT32_MAX : INT32_MIN; /* what is not a number is 0 */
}

int32_t floor_int(double v) {
  const int32_t near = java_int(v);
  return v < (double)near ? (int32_t)((uint32_t)near - 1) : near;
}

float sine(const sines *s, float angle) { return s->of[java_int((double)(angle * 10430.378f)) & 65535]; }
float cosine(const sines *s, float angle) { return s->of[java_int((double)(angle * 10430.378f + 16384.0f)) & 65535]; }
