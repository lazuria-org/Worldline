#include "capsule.h"

typedef struct { bool sky; spot from, to; } box; /* light to look at again */
typedef struct { int64_t time; uint64_t order; spot at; int32_t id; } later;
typedef struct { spot at; int32_t id; bool taken; } key;

/* What holds what is bounded by the game itself: it forgets light beyond a million boxes, and a block waits for one update at a time. */
enum { MOST_BOXES = 1000000, AT_A_TICK = 1000, NEAR = 8, AWAKE_EACH = 19 * 19 };

static chunk **places(const world *w) { return (chunk **)(void *)w->places.base; }
static box *boxes(const world *w) { return (box *)(void *)w->boxes.base; }
static later *laters(const world *w) { return (later *)(void *)w->laters.base; }
static key *keys(const world *w) { return (key *)(void *)w->keys.base; }
static size_t place_of(int x, int z) { return ((uint32_t)x * 0x9e3779b1u ^ (uint32_t)z * 0x85ebca77u) >> 7; }

/* -- Cells ------------------------------------------------------------------------------------- */

void world_make(world *w, int64_t seed, size_t most) {
  if (!w->chunks.base) {
    size_t room = 2;
    while (room < 2 * most) room *= 2;
    w->chunks = arena_new(most * (sizeof(chunk) + 64)), w->places = arena_new(room * sizeof(chunk *));
    w->boxes = arena_new((MOST_BOXES + 1) * sizeof(box)), w->laters = arena_new(most * CHUNK_CELLS * sizeof(later));
    w->keys = arena_new(most * CHUNK_CELLS * 4 * sizeof(key));
    w->walk = arena_new(sizeof w->player / sizeof *w->player * AWAKE_EACH * sizeof(spot));
    w->place_mask = room - 1, w->is = blocks(), sines_make(&w->sines);
  }
  w->chunks.used = w->places.used = w->boxes.used = w->laters.used = w->keys.used = 0;
  memset(arena_more(&w->places, (w->place_mask + 1) * sizeof(chunk *)), 0, (w->place_mask + 1) * sizeof(chunk *));
  w->key_mask = 63, memset(arena_more(&w->keys, 64 * sizeof(key)), 0, 64 * sizeof(key));
  climate_make(&w->climate, seed), java_set_start(&w->awake, sizeof w->player / sizeof *w->player * AWAKE_EACH);
  w->seed = seed, w->time = 0, w->asked = 0, w->players = 0, w->dark = 0, w->raining = w->thundering = false;
  w->rain_time = w->thunder_time = 0, w->rain = w->rain_before = w->thunder = w->thunder_before = 0;
}

chunk *world_chunk(const world *w, int x, int z) {
  for (size_t p = place_of(x, z);; p++) {
    chunk *const c = places(w)[p & w->place_mask];
    if (!c || (c->x == x && c->z == z)) return c;
  }
}

chunk *world_add(world *w, int x, int z) {
  size_t p = place_of(x, z);
  while (places(w)[p & w->place_mask]) p++;
  chunk *const c = places(w)[p & w->place_mask] = arena_take(&w->chunks, sizeof(chunk));
  memset(c, 0, sizeof *c), c->x = x, c->z = z;
  return c;
}

static chunk *chunk_of(const world *w, spot s) { return world_chunk(w, s.x >> 4, s.z >> 4); }

bool world_all_near(const world *w, spot s, int far) {
  for (int x = (s.x - far) >> 4; x <= (s.x + far) >> 4; x++) for (int z = (s.z - far) >> 4; z <= (s.z + far) >> 4; z++) if (!world_chunk(w, x, z)) return false;
  return true;
}

/* -- Light ------------------------------------------------------------------------------------- */

/* Does the box, or the box made a little larger, hold this one too? */
static bool holds(box *b, spot from, spot to) {
  if (from.x < b->from.x - 1 || from.y < b->from.y - 1 || from.z < b->from.z - 1 || to.x > b->to.x + 1 || to.y > b->to.y + 1 || to.z > b->to.z + 1) return false;
  const box old = *b;
  const spot low = {from.x < old.from.x ? from.x : old.from.x, from.y < old.from.y ? from.y : old.from.y, from.z < old.from.z ? from.z : old.from.z};
  const spot high = {to.x > old.to.x ? to.x : old.to.x, to.y > old.to.y ? to.y : old.to.y, to.z > old.to.z ? to.z : old.to.z};
  /* the game counts one less on each side of a box than there is, so a flat one is of size 0 and grows as it likes */
  const int was = (old.to.x - old.from.x) * (old.to.y - old.from.y) * (old.to.z - old.from.z), now = (high.x - low.x) * (high.y - low.y) * (high.z - low.z);
  if (now - was > 2) return false;
  b->from = low, b->to = high;
  return true;
}

static void look_again(world *w, bool sky, spot from, spot to) {
  if (!world_chunk(w, (to.x + from.x) / 2 >> 4, (to.z + from.z) / 2 >> 4)) return;
  const size_t n = w->boxes.used / sizeof(box);
  for (size_t i = 0; i < 5 && i < n; i++) {
    box *const b = &boxes(w)[n - 1 - i];
    if (b->sky == sky && holds(b, from, to)) return;
  }
  *(box *)(void *)arena_more(&w->boxes, sizeof(box)) = (box){sky, from, to};
  if (n >= MOST_BOXES) w->boxes.used = 0;
}

static uint8_t *light_of(chunk *c, bool sky) { return sky ? c->sky : c->lit; }

/* Light that is there; below the world and above it, that of its first and last cell. */
static int light_at(const world *w, bool sky, spot s) {
  chunk *const c = chunk_of(w, s);
  s.y = s.y < 0 ? 0 : s.y >= HIGH ? HIGH - 1 : s.y;
  return half(light_of(c, sky), cell_at(s));
}

static bool open_sky(const chunk *c, spot s) { return s.y >= c->height[(s.z & 15) * 16 + (s.x & 15)]; }

/* A neighbour of a cell whose light changed: has it still the light it should? */
static void look_beside(world *w, bool sky, spot s, int least) {
  const chunk *const c = s.y < 0 || s.y >= HIGH ? NULL : chunk_of(w, s);
  if (!c) return;
  if (sky) least = open_sky(c, s) ? 15 : least;
  else if (w->is->of[c->block[cell_at(s)]].glow > least) least = w->is->of[c->block[cell_at(s)]].glow;
  if (light_at(w, sky, s) != least) look_again(w, sky, s, s);
}

static void light_cell(world *w, chunk *c, const box *b, spot s) {
  const block *const k = &w->is->of[c->block[cell_at(s)]];
  const int own = b->sky ? (open_sky(c, s) ? 15 : 0) : k->glow, dims = larger(k->dims, 1);
  int most = larger(light_at(w, b->sky, (spot){s.x - 1, s.y, s.z}), light_at(w, b->sky, (spot){s.x + 1, s.y, s.z}));
  most = larger(most, larger(light_at(w, b->sky, (spot){s.x, s.y - 1, s.z}), light_at(w, b->sky, (spot){s.x, s.y + 1, s.z})));
  most = larger(most, larger(light_at(w, b->sky, (spot){s.x, s.y, s.z - 1}), light_at(w, b->sky, (spot){s.x, s.y, s.z + 1})));
  const int now = larger(own, most - dims);
  uint8_t *const light = light_of(c, b->sky);
  if (half(light, cell_at(s)) == now) return;
  c->changed = true;
  set_half(light, cell_at(s), now);
  const int next = larger(now - 1, 0);
  look_beside(w, b->sky, (spot){s.x - 1, s.y, s.z}, next);
  look_beside(w, b->sky, (spot){s.x, s.y - 1, s.z}, next);
  look_beside(w, b->sky, (spot){s.x, s.y, s.z - 1}, next);
  if (s.x + 1 >= b->to.x) look_beside(w, b->sky, (spot){s.x + 1, s.y, s.z}, next);
  if (s.y + 1 >= b->to.y) look_beside(w, b->sky, (spot){s.x, s.y + 1, s.z}, next);
  if (s.z + 1 >= b->to.z) look_beside(w, b->sky, (spot){s.x, s.y, s.z + 1}, next);
}

void world_settle_light(world *w) {
  while (w->boxes.used) {
    box b = boxes(w)[w->boxes.used / sizeof(box) - 1];
    w->boxes.used -= sizeof(box);
    b.to.y = b.to.y >= HIGH ? HIGH - 1 : b.to.y;
    for (int x = b.from.x; x <= b.to.x; x++) for (int z = b.from.z; z <= b.to.z; z++) {
      if (!world_all_near(w, (spot){x, 0, z}, 1)) continue;
      chunk *const c = world_chunk(w, x >> 4, z >> 4);
      for (int y = b.from.y; y <= b.to.y; y++) light_cell(w, c, &b, (spot){x, y, z});
    }
  }
}

/* -- The height of a column --------------------------------------------------------------------- */

static int height_at(const world *w, int x, int z) {
  const chunk *const c = world_chunk(w, x >> 4, z >> 4);
  return c ? c->height[(z & 15) * 16 + (x & 15)] : 0;
}

/* Where a column is higher than the one beside it, light comes in from the side. */
static void look_at_wall(world *w, int x, int z, int height) {
  const int other = height_at(w, x, z);
  if (other > height) look_again(w, true, (spot){x, height, z}, (spot){x, other, z});
  if (other < height) look_again(w, true, (spot){x, other, z}, (spot){x, height, z});
}

static void look_at_walls(world *w, int x, int z) {
  const int height = height_at(w, x, z);
  look_at_wall(w, x - 1, z, height), look_at_wall(w, x + 1, z, height), look_at_wall(w, x, z - 1, height), look_at_wall(w, x, z + 1, height);
}

/* How far something that starts at y falls through clear cells. */
static int fall(const world *w, const chunk *c, int x, int y, int z) {
  while (y > 0 && !w->is->of[c->block[cell_at((spot){x, y - 1, z})]].dims) y--;
  return y;
}

void world_light_chunk(world *w, chunk *c) {
  c->changed = true;
  for (int x = 0; x < 16; x++) for (int z = 0; z < 16; z++) {
    c->height[z * 16 + x] = (uint8_t)fall(w, c, x, HIGH - 1, z);
    for (int y = HIGH - 1, light = 15; y > 0; y--) {
      light -= w->is->of[c->block[cell_at((spot){x, y, z})]].dims;
      if (light <= 0) break;
      set_half(c->sky, cell_at((spot){x, y, z}), light);
    }
  }
  for (int x = 0; x < 16; x++) for (int z = 0; z < 16; z++) look_at_walls(w, c->x * 16 + x, c->z * 16 + z);
}

/* A cell of the column changed: it may now be higher or lower. */
static void new_height(world *w, chunk *c, spot s) {
  const int x = s.x & 15, z = s.z & 15, was = c->height[z * 16 + x];
  const int now = fall(w, c, x, larger(s.y + 1, was), z);
  if (now == was) return;
  c->height[z * 16 + x] = (uint8_t)now;
  if (now > was) look_again(w, true, (spot){s.x, was, s.z}, (spot){s.x, now, s.z});
  for (int y = now < was ? now : was; y < (now < was ? was : now); y++) set_half(c->sky, cell_at((spot){x, y, z}), now < was ? 15 : 0);
  int y = now;
  for (int light = 15; y > 0 && light > 0;) {
    const int dims = w->is->of[c->block[cell_at((spot){x, --y, z})]].dims;
    light = larger(light - larger(dims, 1), 0);
    set_half(c->sky, cell_at((spot){x, y, z}), light);
  }
  y = fall(w, c, x, y, z);
  if (y != now) look_again(w, true, (spot){s.x - 1, y, s.z - 1}, (spot){s.x + 1, now, s.z + 1});
}

/* -- Changes ----------------------------------------------------------------------------------- */

static void put(world *w, chunk *c, spot s, int id, int data) {
  const int at = cell_at(s), old = c->block[at];
  c->block[at] = (uint8_t)id, c->changed = true;
  if (w->does[old].removed) w->does[old].removed(w, s);
  set_half(c->data, at, data);
  new_height(w, c, s);
  look_again(w, true, s, s), look_again(w, false, s, s), look_at_walls(w, s.x, s.z);
  if (w->does[id].added) w->does[id].added(w, s);
}

static bool put_new(world *w, spot s, int id, int data) {
  if (s.y < 0 || s.y >= HIGH) return false;
  chunk *const c = chunk_of(w, s);
  if (!c) return true; /* the game says so of a chunk that is not there */
  if (c->block[cell_at(s)] == id && half(c->data, cell_at(s)) == data) return false;
  put(w, c, s, id, data);
  return true;
}

static bool put_new_block(world *w, spot s, int id) {
  if (s.y < 0 || s.y >= HIGH) return false;
  chunk *const c = chunk_of(w, s);
  if (!c) return true;
  if (c->block[cell_at(s)] == id) return false;
  put(w, c, s, id, 0);
  return true;
}

static void tell(world *w, spot s, int by) {
  const deeds *const d = &w->does[block_at(w, s)];
  if (d->told) d->told(w, s, by);
}

static void tell_around(world *w, spot s, int by) {
  tell(w, (spot){s.x - 1, s.y, s.z}, by), tell(w, (spot){s.x + 1, s.y, s.z}, by);
  tell(w, (spot){s.x, s.y - 1, s.z}, by), tell(w, (spot){s.x, s.y + 1, s.z}, by);
  tell(w, (spot){s.x, s.y, s.z - 1}, by), tell(w, (spot){s.x, s.y, s.z + 1}, by);
}

void world_set(world *w, spot s, int id, int data) {
  if (put_new(w, s, id, data)) tell_around(w, s, id);
}

void world_set_block(world *w, spot s, int id) {
  if (put_new_block(w, s, id)) tell_around(w, s, id);
}

void world_set_data(world *w, spot s, int data) {
  if (s.y < 0 || s.y >= HIGH) return;
  chunk *const c = chunk_of(w, s);
  if (c) set_half(c->data, cell_at(s), data), c->changed = true;
  tell_around(w, s, block_at(w, s));
}

/* -- Later -------------------------------------------------------------------------------------- */

static bool sooner(const later *a, const later *b) { return a->time < b->time || (a->time == b->time && a->order < b->order); }
static bool same_key(const key *k, spot s, int id) { return k->id == id && k->at.x == s.x && k->at.y == s.y && k->at.z == s.z; }
static size_t key_of(spot s, int id) { return (place_of(s.x, s.z) ^ (uint32_t)(s.y * 256 + id) * 0xc2b2ae35u) >> 3; }

/* Where the key is, or the free place it would take. */
static size_t find_key(const world *w, spot s, int id) {
  size_t p = key_of(s, id) & w->key_mask;
  while (keys(w)[p].taken && !same_key(&keys(w)[p], s, id)) p = (p + 1) & w->key_mask;
  return p;
}

static void take_key(world *w, spot s, int id) { keys(w)[find_key(w, s, id)] = (key){s, id, true}; }

/* Frees a place and moves up those behind it that would no longer be found. */
static void free_key(world *w, size_t hole) {
  for (size_t p = (hole + 1) & w->key_mask; keys(w)[p].taken; p = (p + 1) & w->key_mask) {
    const size_t home = key_of(keys(w)[p].at, keys(w)[p].id) & w->key_mask;
    if (((p - home) & w->key_mask) >= ((p - hole) & w->key_mask)) keys(w)[hole] = keys(w)[p], hole = p;
  }
  keys(w)[hole].taken = false;
}

static void more_keys(world *w, size_t n) {
  const size_t old = w->key_mask + 1;
  arena_more(&w->keys, old * sizeof(key));
  memset(keys(w), 0, 2 * old * sizeof(key));
  w->key_mask = 2 * old - 1;
  for (size_t i = 0; i < n; i++) take_key(w, laters(w)[i].at, laters(w)[i].id);
}

void world_later(world *w, spot s, int id, int delay) {
  if (!world_all_near(w, s, NEAR)) return;
  const size_t p = find_key(w, s, id);
  if (keys(w)[p].taken) return;
  keys(w)[p] = (key){s, id, true};
  const size_t n = w->laters.used / sizeof(later);
  arena_more(&w->laters, sizeof(later));
  const later l = {w->time + delay, w->asked++, s, id};
  later *const heap = laters(w);
  size_t i = n;
  for (; i && sooner(&l, &heap[(i - 1) / 2]); i = (i - 1) / 2) heap[i] = heap[(i - 1) / 2];
  heap[i] = l;
  if (2 * (n + 1) > w->key_mask) more_keys(w, n + 1);
}

static later take_first(world *w) {
  later *const heap = laters(w);
  const size_t n = w->laters.used / sizeof(later) - 1;
  const later first = heap[0], last = heap[n];
  size_t i = 0;
  for (size_t c = 1; c < n; i = c, c = 2 * i + 1) {
    if (c + 1 < n && sooner(&heap[c + 1], &heap[c])) c++;
    if (sooner(&last, &heap[c])) break;
    heap[i] = heap[c];
  }
  heap[i] = last, w->laters.used -= sizeof(later);
  free_key(w, find_key(w, first.at, first.id));
  return first;
}

void world_due(world *w) {
  size_t n = w->laters.used / sizeof(later);
  for (n = n > AT_A_TICK ? AT_A_TICK : n; n && laters(w)[0].time <= w->time; n--) {
    const later l = take_first(w);
    if (world_all_near(w, l.at, NEAR) && block_at(w, l.at) == l.id && w->does[l.id].due) w->does[l.id].due(w, l.at);
  }
}

size_t world_put_off(const world *w, uint64_t *sum) {
  const size_t n = w->laters.used / sizeof(later);
  *sum = 0;
  for (size_t i = 0; i < n; i++) {
    const later *const l = &laters(w)[i];
    const int64_t part[5] = {l->at.x, l->at.y, l->at.z, l->id, l->time};
    uint64_t h = 0xcbf29ce484222325u;
    for (int k = 0; k < 5; k++) h = (h ^ (uint64_t)part[k]) * 0x100000001b3u;
    *sum += h;
  }
  return n;
}
