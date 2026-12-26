/* The order in which a java.util.HashSet gives back what was put in it. The game walks such sets and draws a chance for each
 * element, so the order decides what happens. */
#ifndef WL_JAVA_SET_H
#define WL_JAVA_SET_H
#include "../base/capsule.h"
typedef struct { spot is; int32_t hash, next, before, up, left, right; bool red, tree; } java_entry; /* 0 is nobody */
typedef struct { arena entries, bins; int32_t count, room; } java_set;

void java_set_start(java_set *s, size_t most);         /* a new one, of most entries at most; all 0 the first time, and its memory is used again */
void java_set_clear(java_set *s);                      /* it keeps its room, which is part of the order */
bool java_set_add(java_set *s, int32_t code, spot is); /* code: its hashCode; false: it was there */
size_t java_set_list(const java_set *s, spot *out);    /* all of them, in order */

/* hashCode of the two keys the game puts in sets. */
static inline int32_t chunk_code(int32_t x, int32_t z) {
  return (int32_t)((x < 0 ? 0x80000000u : 0) | ((uint32_t)x & 0x7fff) << 16 | (z < 0 ? 0x8000u : 0) | ((uint32_t)z & 0x7fff));
}
static inline int32_t spot_code(spot s) { return (int32_t)((uint32_t)s.x * 8976890u + (uint32_t)s.y * 981131u + (uint32_t)s.z); }
#endif
