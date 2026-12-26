#include "capsule.h"
#include "../java_random/capsule.h"

enum { REACH = 8, STONE = 1, GRASS = 2, DIRT = 3, WATER = 8, STILL_WATER = 9, LAVA = 10 };
static const float PI = 3.1415927f;

typedef struct { const sines *s; int cx, cz; uint8_t *blocks; java_random *source; } site;
typedef struct { double x, y, z; float width, yaw, pitch; int at, length; double flat; } tunnel;
typedef struct { int from[3], to[3]; } box;

static int least(int a, int b) { return a < b ? a : b; }
static int most(int a, int b) { return a > b ? a : b; }

static box around(const site *w, const tunnel *t, double wide, double high) {
  return (box){{most(floor_int(t->x - wide) - w->cx * 16 - 1, 0), most(floor_int(t->y - high) - 1, 1), most(floor_int(t->z - wide) - w->cz * 16 - 1, 0)},
               {least(floor_int(t->x + wide) - w->cx * 16 + 1, 16), least(floor_int(t->y + high) + 1, 120), least(floor_int(t->z + wide) - w->cz * 16 + 1, 16)}};
}

static bool wet_column(const uint8_t *column, const box *b, bool wall) {
  for (int y = b->to[1] + 1; y >= b->from[1] - 1; y--) {
    if (column[y] == WATER || column[y] == STILL_WATER) return true;
    if (!wall && y != b->from[1] - 1) y = b->from[1];
  }
  return false;
}

/* Looks for water on the walls of a box, and only there. */
static bool reaches_water(const uint8_t *blocks, const box *b) {
  for (int x = b->from[0]; x < b->to[0]; x++)
    for (int z = b->from[2]; z < b->to[2]; z++) {
      const bool wall = x == b->from[0] || x == b->to[0] - 1 || z == b->from[2] || z == b->to[2] - 1;
      if (wet_column(blocks + BLOCK_AT(x, 0, z), b, wall)) return true;
    }
  return false;
}

static void dig_column(uint8_t *column, const box *b, const tunnel *t, double high, double flat) {
  bool grass = false;
  for (int y = b->to[1] - 1; y >= b->from[1]; y--) {
    const double up = (y + 0.5 - t->y) / high;
    if (up <= -0.7 || flat + up * up >= 1.0) continue;
    uint8_t *is = column + y + 1; /* the game digs one block above the one it measured */
    grass |= *is == GRASS;
    if (*is < STONE || *is > DIRT) continue;
    *is = y < 10 ? LAVA : 0;
    if (y >= 10 && grass && is[-1] == DIRT) is[-1] = GRASS;
  }
}

static bool dig(const site *w, const tunnel *t, double wide, double high) {
  const box b = around(w, t, wide, high);
  if (reaches_water(w->blocks, &b)) return false;
  for (int x = b.from[0]; x < b.to[0]; x++)
    for (int z = b.from[2]; z < b.to[2]; z++) {
      const double dx = (x + w->cx * 16 + 0.5 - t->x) / wide, dz = (z + w->cz * 16 + 0.5 - t->z) / wide;
      dig_column(w->blocks + BLOCK_AT(x, 0, z), &b, t, high, dx * dx + dz * dz);
    }
  return true;
}

static void follow(const site *w, tunnel t) {
  const double cx = w->cx * 16 + 8, cz = w->cz * 16 + 8;
  float turning = 0.0f, tilting = 0.0f;
  java_random r = random_from(random_long(w->source));
  if (t.length <= 0) t.length = REACH * 16 - 16 - random_int(&r, (REACH * 16 - 16) / 4);
  const bool room = t.at == -1;
  if (room) t.at = t.length / 2;
  const int fork = random_int(&r, t.length / 2) + t.length / 4;
  const float straight = random_int(&r, 6) == 0 ? 0.92f : 0.7f;
  for (; t.at < t.length; t.at++) {
    const double wide = 1.5 + (double)(sine(w->s, (float)t.at * PI / (float)t.length) * t.width * 1.0f), high = wide * t.flat;
    const float ahead = cosine(w->s, t.pitch);
    t.x += (double)(cosine(w->s, t.yaw) * ahead), t.y += (double)sine(w->s, t.pitch), t.z += (double)(sine(w->s, t.yaw) * ahead);
    t.pitch = t.pitch * straight + tilting * 0.1f, t.yaw += turning * 0.1f;
    tilting *= 0.9f, turning *= 0.75f;
    const float a = random_float(&r), b = random_float(&r), c = random_float(&r);
    tilting += (a - b) * c * 2.0f;
    const float d = random_float(&r), e = random_float(&r), f = random_float(&r);
    turning += (d - e) * f * 4.0f;
    if (!room && t.at == fork && t.width > 1.0f) {
      for (int side = -1; side <= 1; side += 2)
        follow(w, (tunnel){t.x, t.y, t.z, random_float(&r) * 0.5f + 0.5f, t.yaw + (float)side * (PI / 2.0f), t.pitch / 3.0f, t.at, t.length, 1.0});
      return;
    }
    if (!room && random_int(&r, 4) == 0) continue;
    const double dx = t.x - cx, dz = t.z - cz, left = t.length - t.at, far = (double)(t.width + 2.0f + 16.0f);
    if (dx * dx + dz * dz - left * left > far * far) return;
    if (dig(w, &t, wide, high) && room) return;
  }
}

static void start(const site *w, int ox, int oz) {
  java_random *r = w->source;
  int count = random_int(r, random_int(r, random_int(r, 40) + 1) + 1);
  if (random_int(r, 15) != 0) count = 0;
  while (count-- > 0) {
    const int x = ox * 16 + random_int(r, 16), y = random_int(r, random_int(r, 120) + 8), z = oz * 16 + random_int(r, 16);
    int tunnels = 1;
    if (random_int(r, 4) == 0) {
      follow(w, (tunnel){x, y, z, 1.0f + random_float(r) * 6.0f, 0.0f, 0.0f, -1, -1, 0.5});
      tunnels += random_int(r, 4);
    }
    while (tunnels-- > 0) {
      const float yaw = random_float(r) * PI * 2.0f, pitch = (random_float(r) - 0.5f) * 2.0f / 8.0f, width = random_float(r) * 2.0f;
      follow(w, (tunnel){x, y, z, width + random_float(r), yaw, pitch, 0, 0, 1.0});
    }
  }
}

void caves_carve(const sines *s, int64_t seed, int cx, int cz, uint8_t *blocks) {
  java_random r = random_from(seed);
  const uint64_t by_x = (uint64_t)(random_long(&r) / 2 * 2 + 1), by_z = (uint64_t)(random_long(&r) / 2 * 2 + 1);
  const site w = {s, cx, cz, blocks, &r};
  for (int x = cx - REACH; x <= cx + REACH; x++)
    for (int z = cz - REACH; z <= cz + REACH; z++) {
      r = random_from((int64_t)(((uint64_t)x * by_x + (uint64_t)z * by_z) ^ (uint64_t)seed));
      start(&w, x, z);
    }
}
