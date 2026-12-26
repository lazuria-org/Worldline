#include "capsule.h"

void land_make(land *l, int64_t seed) {
  l->seed = seed;
  climate_make(&l->weather, seed), ground_make(&l->ground, seed), sines_make(&l->sines);
}

void land_chunk(const land *l, int cx, int cz, uint8_t *blocks) {
  weather w;
  climate_area(&l->weather, cx * 16, cz * 16, 16, &w);
  ground_chunk(&l->ground, &w, cx, cz, blocks);
  caves_carve(&l->sines, l->seed, cx, cz, blocks);
}
