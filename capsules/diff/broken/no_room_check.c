/* rejected-by: memory/refuses */
#include "../capsule.h"
/* Writes its report without asking whether it fits. */
str diff(arena *a, str expected_label, str expected, str actual_label, str actual, bool *matched) {
  (void)expected_label, (void)expected, (void)actual_label, (void)actual;
  char *p = a->base + a->used;
  memset(p, 'x', 3000), a->used += 3000, *matched = false;
  return (str){p, 3000};
}
