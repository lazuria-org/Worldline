#include "capsule.h"

enum { FIRST_ROOM = 16, TREE_FROM = 8, TREE_ROOM = 64, LIST_AGAIN = 6 }; /* when a bin turns into a tree, and back */

static java_entry *entries(const java_set *s) { return (java_entry *)(void *)s->entries.base; }
static int32_t *bins(const java_set *s) { return (int32_t *)(void *)s->bins.base; }

void java_set_start(java_set *s, size_t most) {
  if (!s->entries.base) {
    size_t room = FIRST_ROOM;
    while (room < 2 * most) room *= 2;
    s->entries = arena_new((most + 1) * sizeof(java_entry)), s->bins = arena_new(room * sizeof(int32_t));
    arena_more(&s->entries, sizeof(java_entry)); /* nobody */
  }
  s->room = FIRST_ROOM, s->bins.used = 0;
  arena_more(&s->bins, FIRST_ROOM * sizeof(int32_t));
  java_set_clear(s);
}

void java_set_clear(java_set *s) {
  memset(s->bins.base, 0, (size_t)s->room * sizeof(int32_t));
  s->entries.used = sizeof(java_entry), s->count = 0;
}

/* Turns the tree around p: the child on one side takes its place. */
static int32_t turn(java_entry *e, int32_t root, int32_t p, bool to_left) {
  const int32_t c = to_left ? e[p].right : e[p].left, inner = to_left ? e[c].left : e[c].right, above = e[p].up;
  if (to_left) e[p].right = inner, e[c].left = p;
  else e[p].left = inner, e[c].right = p;
  e[inner].up = p;
  e[c].up = above, e[p].up = c;
  if (!above) return e[c].red = false, c;
  if (e[above].left == p) e[above].left = c;
  else e[above].right = c;
  return root;
}

/* Puts the colours right again after x came in; gives the root. Nobody is black, and may be written to. */
static int32_t balance(java_entry *e, int32_t root, int32_t x) {
  e[x].red = true;
  for (;;) {
    int32_t p = e[x].up;
    const int32_t top = e[p].up;
    if (!e[p].red || !top) return root;
    const bool left = e[top].left == p;
    const int32_t other = left ? e[top].right : e[top].left;
    if (e[other].red) {
      e[other].red = e[p].red = false, e[top].red = true, x = top;
      continue;
    }
    if (x == (left ? e[p].right : e[p].left)) root = turn(e, root, p, left), x = p, p = e[x].up;
    e[p].red = false, e[top].red = true;
    root = turn(e, root, top, !left);
  }
}

/* Hangs x in the tree by its hash; gives who is above it. Two that are not equal never have one hash: Java would then look
 * at where they are in memory, and no order could be told. */
static int32_t hang(java_entry *e, int32_t root, int32_t x) {
  for (int32_t p = root;;) {
    int32_t *const side = e[p].hash > e[x].hash ? &e[p].left : &e[p].right;
    if (!*side) return *side = x, e[x].up = p, p;
    p = *side;
  }
}

/* The root is always the first of its bin, whatever the order was. */
static void root_first(java_entry *e, int32_t *bin, int32_t root) {
  const int32_t first = *bin;
  if (root == first) return;
  const int32_t before = e[root].before, next = e[root].next;
  e[next].before = before, e[before].next = next, e[first].before = root;
  e[root].next = first, e[root].before = 0, *bin = root;
}

static void grow_tree(java_entry *e, int32_t *bin) {
  int32_t root = 0;
  for (int32_t x = *bin, before = 0; x; before = x, x = e[x].next) {
    e[x].before = before, e[x].left = e[x].right = e[x].up = 0, e[x].tree = true, e[x].red = false;
    if (root) hang(e, root, x), root = balance(e, root, x);
    else root = x;
  }
  root_first(e, bin, root);
}

/* Twice the bins: each one keeps some of its entries, in order, and the others go to the new bin as far ahead as there were bins. */
static void widen(java_set *s) {
  const int32_t old = s->room;
  memset(arena_more(&s->bins, (size_t)old * sizeof(int32_t)), 0, (size_t)old * sizeof(int32_t));
  s->room = 2 * old;
  java_entry *const e = entries(s);
  for (int32_t *bin = bins(s); bin < bins(s) + old; bin++) {
    int32_t *end[2] = {bin, bin + old}, last[2] = {0, 0}, many[2] = {0, 0};
    const bool tree = e[*bin].tree;
    for (int32_t x = *bin, next; x; x = next) {
      const int side = (e[x].hash & old) != 0;
      next = e[x].next, *end[side] = x, end[side] = &e[x].next, e[x].before = last[side], last[side] = x, many[side]++;
    }
    *end[0] = *end[1] = 0;
    for (int side = 0; tree && side < 2; side++) {
      int32_t *const to = bin + side * old;
      if (many[side] > LIST_AGAIN) {
        if (many[!side]) grow_tree(e, to);
      } else for (int32_t x = *to; x; x = e[x].next) e[x].tree = false;
    }
  }
}

bool java_set_add(java_set *s, int32_t code, spot is) {
  const int32_t hash = (int32_t)((uint32_t)code ^ (uint32_t)code >> 16), x = (int32_t)(s->entries.used / sizeof(java_entry));
  java_entry *const e = entries(s);
  int32_t *const bin = &bins(s)[hash & (s->room - 1)], last = 0, many = 0;
  for (int32_t p = *bin; p; last = p, p = e[p].next, many++) if (e[p].is.x == is.x && e[p].is.y == is.y && e[p].is.z == is.z) return false;
  arena_more(&s->entries, sizeof *e);
  e[x] = (java_entry){.is = is, .hash = hash};
  if (e[*bin].tree) {
    int32_t root = *bin;
    const int32_t above = hang(e, root, x);
    e[x].tree = true, e[x].before = above, e[x].next = e[above].next;
    e[e[x].next].before = x, e[above].next = x;
    root_first(e, bin, balance(e, root, x));
  } else {
    *(last ? &e[last].next : bin) = x;
    if (many >= TREE_FROM) {
      if (s->room < TREE_ROOM) widen(s);
      else grow_tree(e, bin);
    }
  }
  if (++s->count > s->room / 4 * 3) widen(s);
  return true;
}

size_t java_set_list(const java_set *s, spot *out) {
  const java_entry *const e = entries(s);
  size_t n = 0;
  for (int32_t b = 0; b < s->room; b++) for (int32_t x = bins(s)[b]; x; x = e[x].next) out[n++] = e[x].is;
  return n;
}
