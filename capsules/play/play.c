#include "capsule.h"

enum { SIDE = 5, CHUNKS = SIDE * SIDE, WIDE = 16 * SIDE, EAST = WIDE - 32, SHOWN = 64, KINDS = 256 };

typedef struct { int id[KINDS], kinds[KINDS], n; } choice; /* the palette, and how many values the data of each block may have */
typedef struct { str left; arena *out; choice may; arena before; } game;

static void put_char(arena *p, char c) { *arena_more(p, 1) = c; }
static void say(arena *p, const char *text) {
  while (*text) put_char(p, *text++);
}
static void say_number(arena *p, uint64_t v, unsigned base) {
  char digit[20];
  int n = 0;
  do digit[n++] = "0123456789abcdef"[v % base], v /= base;
  while (v);
  while (n) put_char(p, digit[--n]);
}
/* After a space. */
static void say_hex(arena *p, uint64_t v) { put_char(p, ' '), say_number(p, v, 16); }
static void say_int(arena *p, int v) {
  say(p, v < 0 ? " -" : " ");
  say_number(p, v < 0 ? 0u - (uint32_t)v : (uint32_t)v, 10);
}
static void say_sum(arena *p, const char *what, int n, uint64_t sum) {
  if (n) say(p, what), say_int(p, n), say_hex(p, sum), put_char(p, '\n');
}

/* -- Reading ------------------------------------------------------------------------------------ */

/* The number that comes next, or 0 when something else does. */
static int number(str *s) {
  uint32_t v = 0;
  while (s->n && *s->p == ' ') s->p++, s->n--;
  const bool minus = s->n && *s->p == '-';
  if (minus) s->p++, s->n--;
  for (; s->n && *s->p >= '0' && *s->p <= '9'; s->p++, s->n--) v = v * 10 + (uint32_t)(*s->p - '0');
  return (int)(minus ? 0 - v : v);
}
static int within(str *s, int n) {
  const int v = number(s) % n;
  return v < 0 ? v + n : v;
}
/* From -32 to 47: beyond that it comes in again from the other side. */
static int across(str *s) {
  const int v = within(s, WIDE);
  return v < EAST ? v : v - WIDE;
}
static spot place(str *s) {
  const int x = across(s), y = within(s, HIGH);
  return (spot){x, y, across(s)};
}
/* One more on every side, where there is no world. */
static int beyond(str *s, int n, int past) {
  const int v = within(s, n + 2);
  return v <= past ? v : v - n - 2;
}
static spot reach(str *s) {
  const int x = beyond(s, WIDE, EAST), y = beyond(s, HIGH, HIGH);
  return (spot){x, y, beyond(s, WIDE, EAST)};
}

static choice read_palette(const char *text) {
  choice c = {.n = 0};
  str s = {text, strlen(text)};
  while (s.n && c.n < KINDS) {
    const int id = c.id[c.n++] = within(&s, KINDS);
    s.p++, s.n--; /* the colon */
    c.kinds[id] = number(&s);
  }
  return c;
}

/* -- Saying what changed ------------------------------------------------------------------------ */

static uint64_t mix(uint64_t h, const int *v, int n) {
  for (int i = 0; i < n; i++) h = (h ^ (uint64_t)(int64_t)v[i]) * 0x100000001b3u;
  return h;
}

static void arrives(world *w, const arrival *a) {
  static const char *const NAME[] = {[ITEM] = "item", [FALLING_SAND] = "sand", [LIGHTNING] = "lightning"};
  arena *const p = ((game *)w->host)->out;
  const double at[6] = {a->x, a->y, a->z, a->dx, a->dy, a->dz};
  say(p, "+ "), say(p, NAME[a->kind]);
  for (int i = 0; i < 6; i++) say_hex(p, ((union { double d; uint64_t u; }){at[i]}).u);
  if (a->kind != LIGHTNING) say_int(p, a->id);
  if (a->kind == ITEM) say_int(p, a->count), say_int(p, a->damage);
  say(p, "\n");
}

static chunk *nth(const world *w, int i) { return world_chunk(w, i / SIDE - 2, i % SIDE - 2); }

static chunk *before(const game *g) { return (chunk *)(void *)g->before.base; }

static void keep(const world *w, game *g) {
  for (int i = 0; i < CHUNKS; i++) before(g)[i] = *nth(w, i);
}

static void say_state(const world *w, arena *p, char step) {
  uint64_t waiting;
  const size_t n = world_put_off(w, &waiting);
  put_char(p, step), say_hex(p, w->chance.state), say_hex(p, w->math.state), say_int(p, w->picks), say_int(p, w->cave), say_int(p, w->dark);
  say_int(p, w->rain_time), say(p, w->raining ? "+" : "-"), say_int(p, w->thunder_time), say(p, w->thundering ? "+" : "-");
  say_int(p, (int)n), say_hex(p, waiting), put_char(p, '\n');
}

static void say_cell(arena *p, const int v[5]) {
  for (int i = 0; i < 5; i++) say_int(p, v[i]);
  put_char(p, '\n');
}

static void report(world *w, game *g, char step) {
  uint64_t cells = 0xcbf29ce484222325u, light = cells;
  int moved = 0, lights = 0;
  say_state(w, g->out, step);
  for (int i = 0; i < CHUNKS; i++) {
    chunk *const c = nth(w, i), *const old = &before(g)[i];
    if (!c->changed) continue;
    for (int k = 0; k < CHUNK_CELLS; k++) {
      const int v[7] = {c->x * 16 + (k >> 11), k & 127, c->z * 16 + (k >> 7 & 15), c->block[k], half(c->data, k), half(c->sky, k), half(c->lit, k)};
      if (v[3] != old->block[k] || v[4] != half(old->data, k)) {
        if (moved++ < SHOWN) say_cell(g->out, v);
        cells = mix(cells, v, 5);
      }
      if (v[5] != half(old->sky, k) || v[6] != half(old->lit, k)) lights++, light = mix(mix(light, v, 3), v + 5, 2);
    }
    c->changed = false, *old = *c;
  }
  say_sum(g->out, "=", moved, cells), say_sum(g->out, "*", lights, light);
}

/* -- Playing ------------------------------------------------------------------------------------ */

static void fill(world *w, game *g) {
  str *const s = &g->left;
  const spot from = place(s);
  const int dx = within(s, WIDE), dy = within(s, HIGH), dz = within(s, WIDE), id = g->may.id[within(s, g->may.n)], data = within(s, g->may.kinds[id]);
  for (int x = from.x; x <= from.x + dx && x < EAST; x++) for (int z = from.z; z <= from.z + dz && z < EAST; z++) for (int y = from.y; y <= from.y + dy && y < HIGH; y++) {
    chunk *const c = world_chunk(w, x >> 4, z >> 4);
    c->block[cell_at((spot){x, y, z})] = (uint8_t)id, set_half(c->data, cell_at((spot){x, y, z}), data);
  }
  keep(w, g);
}

static void light_all(world *w) {
  for (int i = 0; i < CHUNKS; i++) {
    chunk *const c = nth(w, i);
    memset(c->sky, 0, sizeof c->sky), memset(c->lit, 0, sizeof c->lit), world_light_chunk(w, c);
  }
}

static void sky(world *w, str *s) {
  w->time = within(s, 1 << 20);
  w->raining = within(s, 2), w->rain_time = within(s, 1 << 20);
  w->thundering = within(s, 2), w->thunder_time = within(s, 1 << 20);
  w->rain = w->rain_before = w->raining, w->thunder = w->thunder_before = w->thundering;
}

static void stand(world *w, str *s) {
  const spot at = place(s);
  if (w->players < 4) w->player[w->players].x = at.x + 0.5, w->player[w->players].y = at.y, w->player[w->players].z = at.z + 0.5, w->players++;
}

static void ticks(world *w, game *g) {
  for (int n = within(&g->left, 200); n > 0; n--) day_tick(w), world_settle_light(w), report(w, g, 't');
}

/* A step that a player could make. */
static void act(world *w, game *g, char step) {
  str *const s = &g->left;
  const spot at = reach(s);
  if (step == 'p' || step == 'q') {
    const int id = g->may.id[within(s, g->may.n)];
    if (step == 'q') world_set_block(w, at, id);
    else world_set(w, at, id, within(s, g->may.kinds[id]));
  } else if (step == 'm') {
    const int kinds = g->may.kinds[block_at(w, at)];
    world_set_data(w, at, within(s, kinds | !kinds)); /* what came to be may be of no palette */
  } else {
    const deeds *const d = &w->does[block_at(w, at)];
    if (d->used) d->used(w, at);
  }
}

static void begin(world *w, void (*know)(world *), game *g) {
  int64_t seed = 0, chance = 0;
  if (str_starts(g->left, S("w"))) g->left.p++, g->left.n--, seed = number(&g->left), chance = number(&g->left);
  world_make(w, seed, CHUNKS);
  for (int i = 0; i < CHUNKS; i++) world_add(w, i / SIDE - 2, i % SIDE - 2);
  know(w);
  w->chance = random_from(chance), w->cave = random_int(&w->chance, 12000), w->math = random_from(chance + 2);
  java_random picks = random_from(chance + 1);
  const int64_t two = random_long(&picks); /* nextInt() is its first half, before the second is added */
  w->picks = (int32_t)((two - (int32_t)two) >> 32), w->host = g, w->arrives = arrives;
}

str play(world *w, void (*know)(world *), const char *palette, str situation, arena *out) {
  game g = {situation, out, read_palette(palette), {0}};
  const size_t from = out->used;
  begin(w, know, &g);
  if (!w->host_room.base) w->host_room = arena_new(CHUNKS * sizeof(chunk)), arena_take(&w->host_room, CHUNKS * sizeof(chunk));
  g.before = w->host_room;
  keep(w, &g);
  while (g.left.n) {
    const char step = *g.left.p;
    g.left.p++, g.left.n--;
    if (step == 'y') sky(w, &g.left);
    else if (step == 'f') fill(w, &g);
    else if (step == 'a') stand(w, &g.left);
    else if (step == 't') ticks(w, &g);
    else if (step == 'l') light_all(w), world_settle_light(w), report(w, &g, step);
    else if (memchr("pqmu", step, 4)) act(w, &g, step), world_settle_light(w), report(w, &g, step);
  }
  if (out->used == from) say(out, ".\n");
  return (str){out->base + from, out->used - from};
}
