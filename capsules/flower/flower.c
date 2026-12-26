#include "capsule.h"
#include "../drop/capsule.h"

enum { NEEDS_LIGHT = 8 };

static bool stands(const world *w, spot s) {
  const chunk *const c = world_chunk(w, s.x >> 4, s.z >> 4);
  const int soil = block_at(w, (spot){s.x, s.y - 1, s.z}), at = cell_at(s);
  if (soil != GRASS && soil != DIRT && soil != FARMLAND) return false;
  return half(c->sky, at) >= NEEDS_LIGHT || half(c->lit, at) >= NEEDS_LIGHT || s.y >= c->height[(s.z & 15) * 16 + (s.x & 15)];
}

static void due(world *w, spot s) {
  if (stands(w, s)) return;
  random_float(&w->chance), drop_item(w, s, block_at(w, s), 0); /* the draw decides whether it drops at all, and here it always does */
  world_set_block(w, s, AIR);
}
static void told(world *w, spot s, int by) { (void)by, due(w, s); }

void flower(world *w) { w->does[DANDELION] = w->does[ROSE] = (deeds){.told = told, .due = due}; }
