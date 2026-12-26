/* What a capsule's judge exports to the runner. */
#ifndef CAPSULE_H
#define CAPSULE_H
#include <stddef.h>

typedef void (*cap_fn)(void);
typedef enum { CAP_UNRESOLVED, CAP_PASS, CAP_FAIL } cap_verdict;

typedef struct {
  const char *id;
  const char *seal;
  /* Decides one criterion. Writes the evidence, or the failing input, to `why`. */
  cap_verdict (*check)(cap_fn subject, char *why, size_t size);
} cap_check;

typedef struct {
  const char *symbol;       /* the function a challenger must export */
  cap_fn reference;         /* slow and obvious, never shown to be fast; NULL when the answers are recorded */
  const cap_check *checks;
  size_t count;
  void (*work)(cap_fn subject); /* what is timed */
  int units;                    /* calls of the subject in one `work` */
  /* Runs the subject with less memory than it may need, a little more on each `step`, against a page that
   * faults. Each step has a process of its own: it must finish, or end the program with code 2. */
  void (*starve)(cap_fn subject, int step);
  int steps;
} cap_judge;

/* Every judge exports this. */
const cap_judge *capsule_judge(void);
#endif
