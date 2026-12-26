/* Judge of `block`. The official server's own table gives the answers. A situation is the number of the first of sixteen blocks. */
#include "capsule.h"
#include <stdio.h>
#include <capsule_c/judge.h>

static int bits(float f) { return ((union { float f; int i; }){f}).i; }

static size_t answer(cap_fn all, const char *s, size_t n, char *out, size_t room) {
  const block_table *const table = ((const block_table *(*)(void))all)();
  unsigned from = 0;
  size_t at = 0;
  for (size_t i = 0; i < n; i++) if (s[i] >= '0' && s[i] <= '9') from = (from * 10 + (unsigned)(s[i] - '0')) & 255;
  for (unsigned i = from; i < from + 16; i++) {
    const block *b = &table->of[i & 255];
    const material *m = &table->made[b->of];
    at += (size_t)snprintf(out + at, room - at, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d | %d %d %d %d %d %d %d %d %d\n", bits(b->hardness), bits(b->resistance), bits(b->slip),
                           b->dims, b->glow, b->catches, b->burns, b->rate, b->of, b->push, b->known, b->ticks, b->tells, b->opaque, b->whole,
                           m->liquid, m->solid, m->stops, m->shades, m->burns, m->gives_way, m->opaque, m->by_hand, m->push);
  }
  return at;
}

static const char *const START[] = {"0", "16", "32", "48", "64", "80", "96", "112", "128", "144", "160", "176", "192", "208", "224", "240", NULL};
static const cap_judge JUDGE = {.symbol = "blocks", .answer = answer, .start = START};
const cap_judge *capsule_judge(void) { return &JUDGE; }
