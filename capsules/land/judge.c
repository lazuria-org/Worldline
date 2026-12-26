/* Judge of `land`. The official server's own code gives the answers. A situation is a seed and a chunk. */
#include "capsule.h"
#include <capsule_c/judge.h>

typedef void (*make_fn)(land *, int64_t);
typedef void (*chunk_fn)(const land *, int, int, uint8_t *);

static size_t answer(cap_fn make, const char *s, size_t n, char *out, size_t room) {
  static land l;
  static uint8_t b[CHUNK_BLOCKS];
  uint32_t sums[256];
  str t = {s, n};
  ((make_fn)make)(&l, str_number(&t));
  const int64_t x = str_number(&t) % 1000000, z = str_number(&t) % 1000000;
  ((chunk_fn)cap_symbol("land_chunk"))(&l, (int)x, (int)z, b), column_sums(b, sums);
  return (void)room, memcpy(out, sums, sizeof sums), sizeof sums;
}

static void work(cap_fn make) {
  static land l;
  static uint8_t b[CHUNK_BLOCKS];
  if (l.sines.of[1] == 0.0f) ((make_fn)make)(&l, 17320110707);
  ((chunk_fn)cap_symbol("land_chunk"))(&l, 3, -4, b);
}

static const char *const START[] = {"0 -501 -1543", "10 1756 4008", "0 -1315 -3545", "1 -1241 -3363", "0 -908 -2544", "17320110707 0 0", "1 40 -90", "-7 900 900", "7919 -163 247", "15838 -126 194", "23757 -89 141", "31676 -52 88", "39595 -15 35", "47514 22 -18", "55433 59 -71", "63352 96 -124", "71271 133 -177", "79190 170 -230", "87109 207 -283", "95028 244 -336", "102947 281 -389", "110866 318 -442", "118785 355 -495", "126704 392 -548", "134623 429 -601", "142542 466 -654", "150461 503 -707", "158380 540 -760", "166299 577 -813", "174218 614 -866", "182137 651 -919", "190056 688 -972", "197975 725 -1025", "205894 762 -1078", "213813 799 -1131", "221732 836 -1184", "229651 873 -1237", "237570 910 -1290", "245489 947 -1343", "253408 984 -1396", "261327 1021 -1449", "269246 1058 -1502", "277165 1095 -1555", "285084 1132 -1608", "293003 1169 -1661", "300922 1206 -1714", "308841 1243 -1767", NULL};
static const cap_judge JUDGE = {.symbol = "land_make", .work = work, .units = 1, .answer = answer, .start = START};
const cap_judge *capsule_judge(void) { return &JUDGE; }
