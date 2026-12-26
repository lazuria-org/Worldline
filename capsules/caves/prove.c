/* capc-unwind: 6 */
/* Any tunnel in any chunk within a million of the middle: the box it digs stays in the chunk, and so does each column,
 * whatever is in it. A column is looked at two blocks at a time, at any height: no block depends on how many there are.
 * How a tunnel turns and forks is not here: it touches no block. */
extern double any(void);
extern int any_chunk(void);
extern bool any_wall(void);

static void a_box(void) {
  site w = {NULL, any_chunk(), any_chunk(), NULL, NULL};
  __CPROVER_assume(w.cx > -1000000 && w.cx < 1000000 && w.cz > -1000000 && w.cz < 1000000);
  tunnel t = {any(), any(), any(), 0.0f, 0.0f, 0.0f, 0, 0, 1.0};
  const double wide = any(), high = any();
  __CPROVER_assume(t.x > -2e7 && t.x < 2e7 && t.y > -2e7 && t.y < 2e7 && t.z > -2e7 && t.z < 2e7 && wide > 0.0 && wide < 1e3 && high > 0.0 && high < 1e3);
  const box b = around(&w, &t, wide, high);
  __CPROVER_assert(b.from[0] >= 0 && b.to[0] <= 16 && b.from[2] >= 0 && b.to[2] <= 16, "a box is inside the chunk");
  __CPROVER_assert(b.from[1] >= 1 && b.to[1] <= 120, "a box is above the floor and below the sky");
}

static void a_column(void) {
  uint8_t column[128];
  const tunnel t = {any(), any(), any(), 0.0f, 0.0f, 0.0f, 0, 0, 1.0};
  box part = {{0, any_chunk(), 0}, {16, any_chunk(), 16}};
  __CPROVER_assume(part.from[1] >= 1 && part.from[1] <= 120 && part.to[1] <= 120 && part.to[1] >= part.from[1] && part.to[1] <= part.from[1] + 2);
  const double high = any();
  __CPROVER_assume(high > 0.0);
  wet_column(column, &part, any_wall());
  dig_column(column, &part, &t, high, any());
}

int main(void) {
  if (any_wall()) a_box(); else a_column();
}
