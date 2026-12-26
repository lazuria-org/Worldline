#include "capsule.h"

enum { MELTS_ABOVE = 11 };

bool snow_lies_on(const world *w, spot below) {
  const block *const b = &w->is->of[block_at(w, below)];
  return b->opaque && w->is->made[b->of].stops;
}

static void layer_told(world *w, spot s, int by) {
  (void)by;
  if (!snow_lies_on(w, (spot){s.x, s.y - 1, s.z})) world_set_block(w, s, AIR);
}
static void layer_due(world *w, spot s) {
  const chunk *const c = world_chunk(w, s.x >> 4, s.z >> 4);
  if (half(c->lit, cell_at(s)) > MELTS_ABOVE) world_set_block(w, s, AIR);
}

/* A block of snow would melt by its own light too, but none ever gets into it. */
void snow(world *w) { w->does[SNOW] = (deeds){.told = layer_told, .due = layer_due}; }
