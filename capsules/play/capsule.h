/* Plays a situation in a small world and says what came of it, so that the official server can be asked for the same.
 *
 * The world is 25 chunks, -2 to 2, with nothing around them. A situation is a text of steps: a letter and its numbers; one
 * that is not there is 0, and all are brought into range. x and z go from -32 to 47, y from 0 to 127; p, q, m and u reach
 * one further on every side, where there is no world. A block b is a number of the palette, pairs `block:kinds`, where
 * kinds is how many values its data may have.
 *
 *   w seed chance     only as the first step; `chance` and the four after it seed what the server leaves to the clock
 *   y time rains ticks thunders ticks   the hour, and what the sky is doing for how long
 *   f x y z dx dy dz b data    fills a box without anybody noticing
 *   l                 light, from nothing
 *   p x y z b data    puts a block and tells those around; q x y z b keeps the data of a block that is there already
 *   m x y z data      changes the data of what is there
 *   u x y z           uses what is there
 *   a x y z           a player stands there; up to four
 *   t n               n ticks, up to 199
 *
 * Every tick, and every step but w, y, f and a, gives a line with the state of chance, a line for each thing that came to be, up
 * to 64 cells that changed, and sums of all that changed and of their light. */
#ifndef WL_PLAY_H
#define WL_PLAY_H
#include "../day/capsule.h"
/* know: what teaches the world its blocks. w is all 0 the first time, and its memory is used again after that. */
str play(world *w, void (*know)(world *), const char *palette, str situation, arena *out);

/* The judge of a capsule that teaches blocks to a world, but for its PALETTE. `slow` is a situation worth timing, and the rest
 * are the capsules that teach. The official server plays the same situations: oracle/ask.sh. */
#define PLAY_ANSWERS(slow, ...) \
  static void know(world *w) { \
    static const char *const TEACHES[] = {__VA_ARGS__}; \
    for (size_t i = 0; i < sizeof TEACHES / sizeof *TEACHES; i++) ((void (*)(world *))cap_symbol(TEACHES[i]))(w); \
  } \
  static size_t answer(cap_fn subject, const char *s, size_t n, char *out, size_t room) { \
    static world w; \
    static arena said; \
    (void)subject; \
    if (!said.base) said = ((__typeof__(arena_new) *)cap_symbol("arena_new"))(room); \
    said.used = 0; \
    const str a = ((__typeof__(play) *)cap_symbol("play"))(&w, know, PALETTE, (str){s, n}, &said); \
    return memcpy(out, a.p, a.n), a.n; \
  } \
  static void work(cap_fn subject) { \
    static char out[1 << 20]; \
    answer(subject, slow, sizeof slow - 1, out, sizeof out); \
  }
#define PLAY_JUDGE(function, slow, ...) \
  PLAY_ANSWERS(slow, __VA_ARGS__) \
  static const cap_judge JUDGE = {.symbol = function, .work = work, .units = 1, .answer = answer}; \
  const cap_judge *capsule_judge(void) { return &JUDGE; }
#endif
