/* rejected-by: safety/undefined-behavior */
#include "../capsule.h"
/* Reads the byte after a piece of its arena. It is inside the arena, so only a sanitizer that knows arenas can see it. */
str diff(arena *a, str expected_label, str expected, str actual_label, str actual, bool *matched) {
  (void)expected_label, (void)expected, (void)actual_label, (void)actual;
  char *p = arena_take(a, 16);
  *matched = p[16] == 'x';
  return (str){p, 16};
}
