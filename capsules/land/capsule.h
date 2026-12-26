/* A chunk before anything grows on it: the ground of its climate, with the caves dug. */
#ifndef WL_LAND_H
#define WL_LAND_H
#include "../ground/capsule.h"
typedef struct { int64_t seed; climate weather; ground ground; sines sines; } land; /* read only once made: threads may share it */

void land_make(land *l, int64_t seed);
void land_chunk(const land *l, int cx, int cz, uint8_t *blocks); /* CHUNK_BLOCKS of them */
#endif
