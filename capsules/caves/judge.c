/* Judge of `caves`. The official server's own code gives the answers. A situation is a seed and a chunk, dug in
 * land that is the same everywhere, with ponds, and one more block of water where the last number says, unless it is 0. */
#include "capsule.h"
#include <capsule_c/judge.h>

typedef void (*carve_fn)(const sines *, int64_t, int, int, uint8_t *);

static void land(uint8_t *b) {
  for (int i = 0; i < CHUNK_BLOCKS; i++) {
    const int x = i / 2048, z = i / 128 % 16, y = i % 128;
    b[i] = y == 0 ? 7 : y >= 50 && y < 64 && (x / 4 + z / 4) % 5 == 4 ? 9 : y < 60 ? 1 : y < 90 ? 3 : y == 90 ? 2 : 0;
  }
}

static size_t answer(cap_fn carve, const char *s, size_t n, char *out, size_t room) {
  static sines all;
  static uint8_t b[CHUNK_BLOCKS];
  uint32_t sums[256];
  str t = {s, n};
  if (all.of[1] == 0.0f) sines_make(&all);
  land(b);
  const int64_t seed = str_number(&t), x = str_number(&t) % 1000000, z = str_number(&t) % 1000000;
  const int64_t drop = str_number(&t);
  if (drop) b[BLOCK_AT((int)(drop & 15), 1 + (int)(((drop >> 8) % 126 + 126) % 126), (int)(drop >> 4 & 15))] = 9;
  ((carve_fn)carve)(&all, seed, (int)x, (int)z, b), column_sums(b, sums);
  return (void)room, memcpy(out, sums, sizeof sums), sizeof sums;
}

static void work(cap_fn carve) {
  static sines all;
  static uint8_t b[CHUNK_BLOCKS];
  if (all.of[1] == 0.0f) sines_make(&all);
  land(b), ((carve_fn)carve)(&all, 17320110707, 3, 4, b);
}

static const char *const START[] = {"1 3 4 4209", "3 3 4 10081", "1 40 -90 5000", "7919 -163 247 9000", "15838 -126 194 11111", "17320110707 0 0", "1 40 -90", "-7 900 900", "7919 -163 247", "15838 -126 194", "23757 -89 141", "31676 -52 88", "39595 -15 35", "47514 22 -18", "55433 59 -71", "63352 96 -124", "71271 133 -177", "79190 170 -230", "87109 207 -283", "95028 244 -336", "102947 281 -389", "110866 318 -442", "118785 355 -495", "126704 392 -548", "134623 429 -601", "142542 466 -654", "150461 503 -707", "158380 540 -760", "166299 577 -813", "174218 614 -866", "182137 651 -919", "190056 688 -972", "197975 725 -1025", "205894 762 -1078", "213813 799 -1131", "221732 836 -1184", "229651 873 -1237", NULL};
static const cap_judge JUDGE = {.symbol = "caves_carve", .work = work, .units = 1, .answer = answer, .start = START};
const cap_judge *capsule_judge(void) { return &JUDGE; }
