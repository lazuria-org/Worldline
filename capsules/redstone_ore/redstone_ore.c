#include "capsule.h"

static void touched(world *w, spot s) {
  for (int i = 0; i < 18; i++) random_float(&w->chance); /* where its six sparks appear */
  world_set_block(w, s, LIT_REDSTONE_ORE);
}
static void fades(world *w, spot s) { world_set_block(w, s, REDSTONE_ORE); }

void redstone_ore(world *w) {
  w->does[REDSTONE_ORE] = (deeds){.used = touched};
  w->does[LIT_REDSTONE_ORE] = (deeds){.used = touched, .due = fades};
}
