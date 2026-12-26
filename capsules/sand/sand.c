#include "capsule.h"

enum { FAR = 32 }; /* it falls as a thing that moves only where all is loaded this far away */

static void wait(world *w, spot s) {
  const int id = block_at(w, s);
  world_later(w, s, id, w->is->of[id].rate);
}
static void told(world *w, spot s, int by) { (void)by, wait(w, s); }

static bool holds_nothing(const world *w, spot s) {
  const int id = block_at(w, s);
  return id == AIR || id == FIRE || w->is->made[w->is->of[id].of].liquid;
}

static void due(world *w, spot s) {
  const int id = block_at(w, s);
  if (!holds_nothing(w, (spot){s.x, s.y - 1, s.z})) return;
  if (world_all_near(w, s, FAR)) {
    w->arrives(w, &(arrival){.x = (double)((float)s.x + 0.5f), .y = (double)((float)s.y + 0.5f), .z = (double)((float)s.z + 0.5f), .kind = FALLING_SAND, .id = id});
    return;
  }
  world_set_block(w, s, AIR);
  while (s.y > 0 && holds_nothing(w, (spot){s.x, s.y - 1, s.z})) s.y--;
  if (s.y > 0) world_set_block(w, s, id);
}

void sand(world *w) { w->does[SAND] = w->does[GRAVEL] = (deeds){.added = wait, .told = told, .due = due}; }
