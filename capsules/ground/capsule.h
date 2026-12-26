/* The shape of the land and what covers it: stone, water and ice, then grass, sand and bedrock. No caves and no trees. */
#ifndef WL_GROUND_H
#define WL_GROUND_H
#include "../caves/capsule.h"
#include "../climate/capsule.h"
typedef struct { octave low[16], high[16], between[8], beach[4], depth[4], rough[10], tall[16], forest[8]; } ground;

void ground_make(ground *g, int64_t seed);
void ground_chunk(const ground *g, const weather *w, int cx, int cz, uint8_t *blocks); /* CHUNK_BLOCKS of them; w is of this chunk */
#endif
