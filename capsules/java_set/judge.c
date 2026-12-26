/* Judge of `java_set`. A real java.util.HashSet gives the answers. A situation is groups of four numbers: how, x, y, z.
 * how 0: one place; 1: the chunks around x, z, as far as y; 2: clear it. After each group comes a sum of the order. */
#include "capsule.h"
#include <stdio.h>
#include <capsule_c/judge.h>

static size_t answer(cap_fn start, const char *s, size_t n, char *out, size_t room) {
  static java_set set;
  static spot all[20000];
  size_t at = 0;
  str t = {s, n};
  bool (*const add)(java_set *, int32_t, spot) = (bool (*)(java_set *, int32_t, spot))cap_symbol("java_set_add");
  ((void (*)(java_set *, size_t))start)(&set, 20000);
  for (int group = 0; group < 40 && t.n; group++) {
    const int how = (int)(str_number(&t) & 3), x = (int)(str_number(&t) % 1000000), y = (int)(str_number(&t) & 127), z = (int)(str_number(&t) % 1000000), far = y % 10;
    int fresh = 0;
    if (how == 2) ((void (*)(java_set *))cap_symbol("java_set_clear"))(&set);
    else if (how == 1) { for (int i = x - far; i <= x + far; i++) for (int k = z - far; k <= z + far; k++) fresh += add(&set, chunk_code(i, k), (spot){i, 0, k}); }
    else fresh = add(&set, spot_code((spot){x, y, z}), (spot){x, y, z});
    const size_t many = ((size_t (*)(const java_set *, spot *))cap_symbol("java_set_list"))(&set, all);
    uint32_t sum = 0x811c9dc5;
    for (size_t i = 0; i < many; i++) sum = (((sum ^ (uint32_t)all[i].x) * 16777619 ^ (uint32_t)all[i].y) * 16777619 ^ (uint32_t)all[i].z) * 16777619;
    at += (size_t)snprintf(out + at, room - at, "%d %zu %x\n", fresh, many, sum);
  }
  if (!at) out[at++] = '.';
  return at;
}

static void work(cap_fn start) {
  static java_set set;
  static spot all[400];
  ((void (*)(java_set *, size_t))start)(&set, 400);
  bool (*const add)(java_set *, int32_t, spot) = (bool (*)(java_set *, int32_t, spot))cap_symbol("java_set_add");
  for (int x = -9; x <= 9; x++) for (int z = -9; z <= 9; z++) add(&set, chunk_code(x, z), (spot){x, 0, z});
  ((size_t (*)(const java_set *, spot *))cap_symbol("java_set_list"))(&set, all);
}

static const cap_judge JUDGE = {.symbol = "java_set_start", .work = work, .units = 1, .answer = answer};
const cap_judge *capsule_judge(void) { return &JUDGE; }
