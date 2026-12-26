/* The caves of a chunk: tunnels that start in any chunk up to 8 away and are dug where they cross this one. */
#ifndef WL_CAVES_H
#define WL_CAVES_H
#include "../java_math/capsule.h"
enum { CHUNK_BLOCKS = 16 * 16 * 128 };
#define BLOCK_AT(x, y, z) (((x) * 16 + (z)) * 128 + (y)) /* the game's order: y fastest, then z, then x */
/* A sum for each column of a chunk, so that a difference says where it is. */
static inline void column_sums(const uint8_t *blocks, uint32_t sums[256]) {
  for (int c = 0; c < 256; c++) {
    sums[c] = 0x811c9dc5;
    for (int y = 0; y < 128; y++) sums[c] = (sums[c] ^ blocks[c * 128 + y]) * 16777619;
  }
}

void caves_carve(const sines *s, int64_t seed, int cx, int cz, uint8_t *blocks);
#endif
