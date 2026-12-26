/* The game's own sine, a table, and how Java makes a double whole. */
#ifndef WL_JAVA_MATH_H
#define WL_JAVA_MATH_H
#include "../base/capsule.h"
typedef struct { float of[65536]; } sines;
void sines_make(sines *s);
float sine(const sines *s, float angle);
float cosine(const sines *s, float angle);
int32_t java_int(double v);  /* toward zero, and as far as it goes when v does not fit */
int32_t floor_int(double v); /* downward */
#endif
