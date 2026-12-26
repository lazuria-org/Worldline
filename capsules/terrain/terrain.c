#include "../base/capsule.h"
#include "../land/capsule.h"
#include "../sha256/capsule.h"
#include <stdio.h>

enum { WITH_DATA = CHUNK_BLOCKS + CHUNK_BLOCKS / 2 }; /* a trace hashes blocks and then their data, which is 0 for now */

int main(int argc, char **argv) {
  if (argc != 5) die("usage: terrain SEED X Z SIDE");
  int64_t n[4];
  for (int i = 0; i < 4; i++) {
    str s = {argv[i + 1], strlen(argv[i + 1])};
    n[i] = str_number(&s);
  }
  if (n[1] < -1000000 || n[1] > 1000000 || n[2] < -1000000 || n[2] > 1000000 || n[3] < 1 || n[3] > 10000) die("X and Z go to a million, SIDE from 1 to 10000");
  arena a = arena_new(sizeof(land) + WITH_DATA + 4096);
  land *l = arena_take(&a, sizeof *l);
  uint8_t *chunk = arena_take(&a, WITH_DATA);
  land_make(l, n[0]);
  for (int x = (int)n[1]; x < n[1] + n[3]; x++)
    for (int z = (int)n[2]; z < n[2] + n[3]; z++) {
      land_chunk(l, x, z, chunk);
      printf("h %d %d %.16s\n", x, z, sha256((str){(const char *)chunk, WITH_DATA}).hex);
    }
  if (fflush(stdout)) die("the report could not be written");
  return 0;
}
