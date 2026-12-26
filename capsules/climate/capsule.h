/* How warm and how wet each column of the world is, and the biome that makes. */
#ifndef WL_CLIMATE_H
#define WL_CLIMATE_H
#include "../noise/capsule.h"
typedef struct { octave warmth[4], wetness[4], detail[2]; } climate;
typedef enum { RAINFOREST, SWAMPLAND, SEASONAL_FOREST, FOREST, SAVANNA, SHRUBLAND, TAIGA, DESERT, PLAINS, ICE_DESERT, TUNDRA } biome;
typedef struct { double warm[256], wet[256]; biome is[256]; } weather;

void climate_make(climate *c, int64_t seed);
void climate_area(const climate *c, int x, int z, int side, weather *out); /* side by side columns from x, z; z fastest; side up to 16 */
#endif
