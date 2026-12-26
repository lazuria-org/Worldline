#include "capsule.h"
#include "../snow/capsule.h"
#include <math.h>

enum { AWAKE = 9, PICKS = 80 }; /* chunks around a player, and blocks picked in each one at every tick */

/* Rain or thunder turns on and off by itself, after a time that is drawn. */
static void turn(world *w, bool *is, int *left, int least_on) {
  if (*left <= 0) *left = *is ? random_int(&w->chance, 12000) + least_on : random_int(&w->chance, 168000) + 12000;
  else if (--*left <= 0) *is = !*is;
}

static float toward(float now, bool on) {
  const float next = (float)((double)now + (on ? 0.01 : -0.01));
  return next < 0.0f ? 0.0f : next > 1.0f ? 1.0f : next;
}

static void weather_turns(world *w) {
  turn(w, &w->thundering, &w->thunder_time, 3600), turn(w, &w->raining, &w->rain_time, 12000);
  w->rain_before = w->rain, w->rain = toward(w->rain, w->raining);
  w->thunder_before = w->thunder, w->thunder = toward(w->thunder, w->thundering);
}

/* How strong it is a tick after the one before, as the game works it out. */
static float rain_now(const world *w) { return w->rain_before + (w->rain - w->rain_before); }
static float thunder_now(const world *w) { return (w->thunder_before + (w->thunder - w->thunder_before)) * rain_now(w); }

static float sun_angle(int64_t time) {
  float at = ((float)(int)(time % 24000) + 1.0f) / 24000.0f - 0.25f;
  if (at < 0.0f) at += 1.0f;
  const float bent = 1.0f - (float)((cos((double)at * 3.141592653589793) + 1.0) / 2.0);
  return at + (bent - at) / 3.0f;
}

static int darkness(const world *w) {
  float day = 1.0f - (cosine(&w->sines, sun_angle(w->time) * 3.1415927f * 2.0f) * 2.0f + 0.5f);
  day = 1.0f - (day < 0.0f ? 0.0f : day > 1.0f ? 1.0f : day);
  day = (float)((double)day * (1.0 - (double)(rain_now(w) * 5.0f) / 16.0));
  day = (float)((double)day * (1.0 - (double)(thunder_now(w) * 5.0f) / 16.0));
  return (int)((1.0f - day) * 11.0f);
}

/* Just above the highest cell that stops or wets what falls; -1 when there is none. */
static int top_of(const world *w, int x, int z) {
  for (int y = HIGH - 1; y > 0; y--) {
    const material *const m = &w->is->made[w->is->of[block_at(w, (spot){x, y, z})].of];
    if (m->stops || m->liquid) return y + 1;
  }
  return -1;
}

static biome biome_at(const world *w, int x, int z) {
  weather here;
  climate_area(&w->climate, x, z, 1, &here);
  return here.is[0];
}
static bool snows(biome b) { return b == TAIGA || b == ICE_DESERT || b == TUNDRA; }

/* Rain falls there; where it does, lightning may strike. */
static bool rains_on(const world *w, spot s) {
  const chunk *const c = world_chunk(w, s.x >> 4, s.z >> 4);
  if (!((double)rain_now(w) > 0.2) || !c || s.y < c->height[(s.z & 15) * 16 + (s.x & 15)] || top_of(w, s.x, s.z) > s.y) return false;
  const biome b = biome_at(w, s.x, s.z);
  return !snows(b) && b != DESERT;
}

static int pick(world *w) {
  w->picks = (int32_t)((uint32_t)w->picks * 3u + 1013904223u);
  return w->picks >> 2;
}

/* A dark place in a cave, with a player near but not too near, makes a sound: only the draws of it matter here. */
static void cave_sounds(world *w, spot at) {
  const int p = pick(w);
  const spot s = {at.x + (p & 15), p >> 16 & 127, at.z + (p >> 8 & 15)};
  const chunk *const c = world_chunk(w, s.x >> 4, s.z >> 4);
  if (block_at(w, s)) return;
  const int sky = c ? half(c->sky, cell_at(s)) : 0, lit = c ? half(c->lit, cell_at(s)) : 0;
  if (lit > random_int(&w->chance, 8) || sky) return;
  double nearest = 64.0;
  for (int i = 0; i < w->players; i++) {
    const double x = w->player[i].x - (s.x + 0.5), y = w->player[i].y - (s.y + 0.5), z = w->player[i].z - (s.z + 0.5), far = x * x + y * y + z * z;
    nearest = far < nearest ? far : nearest;
  }
  if (nearest < 64.0 && nearest > 4.0) random_float(&w->chance), w->cave = random_int(&w->chance, 12000) + 6000;
}

static void lightning(world *w, spot at) {
  const int p = pick(w), x = at.x + (p & 15), z = at.z + (p >> 8 & 15), y = top_of(w, x, z);
  if (rains_on(w, (spot){x, y, z}) && w->arrives) w->arrives(w, &(arrival){.x = x, .y = y, .z = z, .kind = LIGHTNING});
}

static void snow_falls(world *w, spot at) {
  const int p = pick(w), x = at.x + (p & 15), z = at.z + (p >> 8 & 15), y = top_of(w, x, z);
  const chunk *const c = world_chunk(w, at.x >> 4, at.z >> 4);
  if (y < 0 || y >= HIGH || !snows(biome_at(w, x, z)) || half(c->lit, cell_at((spot){x, y, z})) >= 10) return;
  if ((double)rain_now(w) > 0.2 && !block_at(w, (spot){x, y, z}) && snow_lies_on(w, (spot){x, y - 1, z})) world_set_block(w, (spot){x, y, z}, SNOW);
}

static void chance_picks(world *w) {
  spot *const at = (spot *)(void *)w->walk.base;
  java_set_clear(&w->awake), w->walk.used = 0;
  for (int i = 0; i < w->players; i++) {
    const int x = floor_int(w->player[i].x / 16.0), z = floor_int(w->player[i].z / 16.0);
    for (int dx = -AWAKE; dx <= AWAKE; dx++) for (int dz = -AWAKE; dz <= AWAKE; dz++) java_set_add(&w->awake, chunk_code(x + dx, z + dz), (spot){(x + dx) * 16, 0, (z + dz) * 16});
  }
  if (w->cave > 0) w->cave--;
  arena_more(&w->walk, (size_t)w->awake.count * sizeof(spot));
  const size_t n = java_set_list(&w->awake, at);
  for (size_t i = 0; i < n; i++) {
    if (!w->cave) cave_sounds(w, at[i]);
    if (!random_int(&w->chance, 100000) && (double)rain_now(w) > 0.2 && (double)thunder_now(w) > 0.9) lightning(w, at[i]);
    if (!random_int(&w->chance, 16)) snow_falls(w, at[i]);
    const chunk *const c = world_chunk(w, at[i].x >> 4, at[i].z >> 4);
    for (int k = 0; k < PICKS; k++) {
      const int p = pick(w);
      const spot s = {at[i].x + (p & 15), p >> 16 & 127, at[i].z + (p >> 8 & 15)};
      const int id = c ? c->block[cell_at(s)] : AIR;
      if (w->is->of[id].ticks && w->does[id].due) w->does[id].due(w, s);
    }
  }
}

void day_tick(world *w) {
  weather_turns(w);
  w->dark = darkness(w);
  w->time++;
  world_due(w);
  chance_picks(w);
}
