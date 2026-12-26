/* java.util.Random, whose numbers decide everything in the game. */
#ifndef WL_JAVA_RANDOM_H
#define WL_JAVA_RANDOM_H
#include "../base/capsule.h"
typedef struct { uint64_t state; } java_random;
java_random random_from(int64_t seed);
int32_t random_int(java_random *r, int32_t bound); /* 0 to bound - 1; bound is above 0 */
int64_t random_long(java_random *r);
float random_float(java_random *r);
double random_double(java_random *r);
#endif
