#include "capsule.h"

/* Somewhere in the middle of the cell, away from its walls. */
static double inside(world *w) { return (double)(random_float(&w->chance) * 0.7f) + (double)(1.0f - 0.7f) * 0.5; }
static double jump(world *w) { return (double)(float)(random_double(&w->math) * (double)0.2f - (double)0.1f); }

void drop_item(world *w, spot s, int id, int damage) {
  const double x = s.x + inside(w), y = s.y + inside(w), z = s.z + inside(w);
  random_double(&w->math), random_double(&w->math); /* how it bobs and where it looks */
  const double dx = jump(w), dz = jump(w);
  w->arrives(w, &(arrival){x, y, z, dx, (double)0.2f, dz, ITEM, id, 1, damage});
}
