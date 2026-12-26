/* A world as its blocks see it: cells with their data and light, who is told when one changes, and what was put off for later.
 * Capsules that know blocks fill `does`; the server's order of things is up to `day`. */
#ifndef WL_CELLS_H
#define WL_CELLS_H
#include "../block/capsule.h"
#include "../climate/capsule.h"
#include "../java_math/capsule.h"
#include "../java_random/capsule.h"
#include "../java_set/capsule.h"

enum { HIGH = 128, CHUNK_CELLS = 16 * 16 * HIGH };
typedef struct {
  int x, z;
  bool changed; /* since whoever cares last looked */
  uint8_t height[256]; /* above it light falls straight down; by z * 16 + x, unlike the cells */
  uint8_t block[CHUNK_CELLS], data[CHUNK_CELLS / 2], sky[CHUNK_CELLS / 2], lit[CHUNK_CELLS / 2]; /* y fastest, then z, then x */
} chunk;

typedef struct world world;
typedef struct { /* what a block does; NULL: nothing */
  void (*added)(world *w, spot s);
  void (*removed)(world *w, spot s);
  void (*told)(world *w, spot s, int by); /* a neighbour changed; by: the block it is now, or was */
  void (*due)(world *w, spot s);          /* the update it asked for has come, or chance picked it */
  void (*used)(world *w, spot s);         /* a player's hand */
} deeds;

typedef struct { double x, y, z, dx, dy, dz; int kind, id, count, damage; } arrival; /* something that moves comes to be */
enum { ITEM, FALLING_SAND, LIGHTNING };

struct world {
  const block_table *is;
  deeds does[256];
  void (*arrives)(world *w, const arrival *a); /* told of what comes to be; NULL: nobody is */
  void *host;                                  /* of whoever runs the world */
  arena host_room;
  int64_t seed, time;
  java_random chance, math; /* World.rand and Math.random */
  int dark;                 /* light that night and rain take from the sky */
  bool raining, thundering; /* what the sky is turning to, and until when */
  int rain_time, thunder_time;
  float rain, rain_before, thunder, thunder_before;
  int32_t picks, cave; /* where chance looks for a block next, and ticks until a cave may sound */
  struct { double x, y, z; } player[64];
  int players;
  climate climate;
  sines sines;
  java_set awake; /* chunks near a player */
  arena walk;     /* and room to list them */
  /* private to `cells` */
  arena chunks, places, boxes, laters, keys;
  size_t place_mask, key_mask;
  uint64_t asked;
};

void world_make(world *w, int64_t seed, size_t most); /* most: chunks it will ever have. All 0 the first time; later its memory is used again */
chunk *world_add(world *w, int x, int z);             /* of air, and dark */
chunk *world_chunk(const world *w, int x, int z);     /* NULL when it is not there */
bool world_all_near(const world *w, spot s, int far); /* all the chunks of the places up to `far` away are there */
void world_light_chunk(world *w, chunk *c);           /* its first light, straight from above */
void world_settle_light(world *w);
void world_set(world *w, spot s, int id, int data);   /* put, and tell those around */
void world_set_block(world *w, spot s, int id);
void world_set_data(world *w, spot s, int data);
void world_later(world *w, spot s, int id, int delay); /* calls its `due` then, if the block is still there */
void world_due(world *w);                              /* what was put off until now, up to 1000 */
size_t world_put_off(const world *w, uint64_t *sum);   /* how many updates wait, and a sum of them all */

static inline int cell_at(spot s) { return ((s.x & 15) * 16 + (s.z & 15)) * HIGH + s.y; }
static inline int half(const uint8_t *a, int i) { return a[i >> 1] >> (i & 1) * 4 & 15; }
static inline void set_half(uint8_t *a, int i, int v) { a[i >> 1] = (uint8_t)(i & 1 ? (a[i >> 1] & 15) | v << 4 : (a[i >> 1] & 0xf0) | v); }

static inline int block_at(const world *w, spot s) {
  const chunk *c = s.y < 0 || s.y >= HIGH ? NULL : world_chunk(w, s.x >> 4, s.z >> 4);
  return c ? c->block[cell_at(s)] : AIR;
}
static inline int data_at(const world *w, spot s) {
  const chunk *c = s.y < 0 || s.y >= HIGH ? NULL : world_chunk(w, s.x >> 4, s.z >> 4);
  return c ? half(c->data, cell_at(s)) : 0;
}
#endif
