#include "capsule.h"

enum { SEA = 64, WIDE = 5, HIGH = 17, STONE = 1, GRASS = 2, DIRT = 3, BEDROCK = 7, WATER = 9, SAND = 12, GRAVEL = 13, SANDSTONE = 24, ICE = 79 };
typedef struct { double middle, steep; } column; /* where the land tends to end, and how fast stone turns into air */

static column column_of(double rough, double tall, double dryness) {
  const double dry = dryness * dryness;
  double steep = (rough + 256.0) / 512.0 * (1.0 - dry * dry), up = tall / 8000.0;
  if (steep > 1.0) steep = 1.0;
  if (up < 0.0) up = -up * 0.3;
  up = up * 3.0 - 2.0;
  if (up < 0.0) up = up / 2.0 / 1.4 / 2.0, steep = 0.0;
  else up = (up > 1.0 ? 1.0 : up) / 8.0;
  if (steep < 0.0) steep = 0.0;
  return (column){(double)HIGH / 2.0 + up * (double)HIGH / 16.0 * 4.0, steep + 0.5};
}

static double density(int y, column c, double low, double high, double between) {
  double fall = (y - c.middle) * 12.0 / c.steep;
  if (fall < 0.0) fall *= 4.0;
  const double a = low / 512.0, b = high / 512.0, t = (between / 10.0 + 1.0) / 2.0;
  const double v = (t < 0.0 ? a : t > 1.0 ? b : a + (b - a) * t) - fall;
  if (y <= HIGH - 4) return v;
  const double top = (double)((float)(y - (HIGH - 4)) / 3.0f); /* the sky is always empty */
  return v * (1.0 - top) + -10.0 * top;
}

static void densities(const ground *g, const weather *w, int cx, int cz, double *out) {
  const double k = 684.412, x = cx * 4, z = cz * 4;
  double rough[WIDE * WIDE], tall[WIDE * WIDE], between[WIDE * WIDE * HIGH], low[WIDE * WIDE * HIGH], high[WIDE * WIDE * HIGH];
  noise_field(g->rough, 10, &(lattice){{x, 10.0, z}, {1.121, 1.0, 1.121}, {WIDE, 1, WIDE}}, rough);
  noise_field(g->tall, 16, &(lattice){{x, 10.0, z}, {200.0, 1.0, 200.0}, {WIDE, 1, WIDE}}, tall);
  noise_field(g->between, 8, &(lattice){{x, 0.0, z}, {k / 80.0, k / 160.0, k / 80.0}, {WIDE, HIGH, WIDE}}, between);
  noise_field(g->low, 16, &(lattice){{x, 0.0, z}, {k, k, k}, {WIDE, HIGH, WIDE}}, low);
  noise_field(g->high, 16, &(lattice){{x, 0.0, z}, {k, k, k}, {WIDE, HIGH, WIDE}}, high);
  for (int i = 0; i < WIDE * WIDE; i++) {
    const int from = (i / WIDE * 3 + 1) * 16 + i % WIDE * 3 + 1;
    const column c = column_of(rough[i], tall[i], 1.0 - w->wet[from] * w->warm[from]);
    for (int y = 0, at = i * HIGH; y < HIGH; y++, at++) out[at] = density(y, c, low[at], high[at], between[at]);
  }
}

/* Between the points of the grid, 4 by 8 by 4 blocks apart, density changes evenly. */
static void fill_cell(const double *d, const weather *w, int gx, int gy, int gz, uint8_t *blocks) {
  const double *p[4] = {d + (gx * WIDE + gz) * HIGH + gy, d + (gx * WIDE + gz + 1) * HIGH + gy, d + ((gx + 1) * WIDE + gz) * HIGH + gy, d + ((gx + 1) * WIDE + gz + 1) * HIGH + gy};
  double at[4], step[4];
  for (int i = 0; i < 4; i++) at[i] = p[i][0], step[i] = (p[i][1] - p[i][0]) * 0.125;
  for (int y = gy * 8; y < gy * 8 + 8; y++) {
    double a = at[0], b = at[1];
    for (int x = gx * 4; x < gx * 4 + 4; x++) {
      double v = a;
      for (int z = gz * 4; z < gz * 4 + 4; z++, v += (b - a) * 0.25)
        blocks[BLOCK_AT(x, y, z)] = v > 0.0 ? STONE : y >= SEA ? 0 : y == SEA - 1 && w->warm[x * 16 + z] < 0.5 ? ICE : WATER;
      a += (at[2] - at[0]) * 0.25, b += (at[3] - at[1]) * 0.25;
    }
    for (int i = 0; i < 4; i++) at[i] += step[i];
  }
}

typedef struct { bool sand, gravel; int depth; } shore;

static void cover(uint8_t *blocks, biome is, shore s, java_random *r) {
  const uint8_t own = is == DESERT || is == ICE_DESERT ? SAND : 0;
  uint8_t top = own ? own : GRASS, under = own ? own : DIRT;
  int left = -1; /* how much is still to cover, or -1 while in the open */
  for (int y = 127; y >= 0; y--) {
    if (y <= random_int(r, 5)) { blocks[y] = BEDROCK; continue; }
    if (blocks[y] == 0) left = -1;
    if (blocks[y] != STONE || left == 0) continue;
    if (left > 0) {
      blocks[y] = under;
      if (--left == 0 && under == SAND) left = random_int(r, 4), under = SANDSTONE;
      continue;
    }
    if (s.depth <= 0) top = 0, under = STONE;
    else if (y >= SEA - 4 && y <= SEA + 1) {
      top = own ? own : GRASS, under = own ? own : DIRT;
      if (s.gravel) top = 0, under = GRAVEL;
      if (s.sand) top = under = SAND;
    }
    if (y < SEA && top == 0) top = WATER;
    left = s.depth, blocks[y] = y >= SEA - 1 ? top : under;
  }
}

void ground_make(ground *g, int64_t seed) {
  java_random r = random_from(seed);
  noise_make(g->low, 16, &r), noise_make(g->high, 16, &r), noise_make(g->between, 8, &r), noise_make(g->beach, 4, &r);
  noise_make(g->depth, 4, &r), noise_make(g->rough, 10, &r), noise_make(g->tall, 16, &r), noise_make(g->forest, 8, &r);
}

void ground_chunk(const ground *g, const weather *w, int cx, int cz, uint8_t *blocks) {
  const double k = 0.03125, x = cx * 16, z = cz * 16;
  double d[WIDE * WIDE * HIGH], sand[256], gravel[256], depth[256];
  densities(g, w, cx, cz, d);
  for (int i = 0; i < 4 * 4 * 16; i++) fill_cell(d, w, i / 64, i % 16, i / 16 % 4, blocks);
  noise_field(g->beach, 4, &(lattice){{x, z, 0.0}, {k, k, 1.0}, {16, 16, 1}}, sand);
  noise_field(g->beach, 4, &(lattice){{x, 109.0134, z}, {k, 1.0, k}, {16, 1, 16}}, gravel);
  noise_field(g->depth, 4, &(lattice){{x, z, 0.0}, {k * 2.0, k * 2.0, k * 2.0}, {16, 16, 1}}, depth);
  java_random r = random_from((int64_t)((uint64_t)cx * 341873128712u + (uint64_t)cz * 132897987541u));
  for (int i = 0; i < 256; i++) { /* the game walks columns by z and reads the climate by x */
    const int at = i % 16 * 16 + i / 16;
    const bool is_sand = sand[at] + random_double(&r) * 0.2 > 0.0, is_gravel = gravel[at] + random_double(&r) * 0.2 > 3.0;
    cover(blocks + at * 128, w->is[at], (shore){is_sand, is_gravel, java_int(depth[at] / 3.0 + 3.0 + random_double(&r) * 0.25)}, &r);
  }
}
