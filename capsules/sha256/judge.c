/* Judge of `sha256`. The reference uses the JDK provider. TinyCC builds the portable path and Clang the one with CPU
 * instructions, so the same answers judge both. */
#include "capsule.h"
#include <capsule_c/judge.h>

typedef sha256_hex (*sha_fn)(str);

static size_t answer(cap_fn subject, const char *s, size_t n, char *out, size_t room) {
  (void)room;
  memcpy(out, ((sha_fn)subject)((str){s, n}).hex, 65);
  return strlen(out);
}

static void work(cap_fn subject) {
  static char bytes[1 << 20];
  ((sha_fn)subject)((str){bytes, sizeof bytes});
}

#define EIGHT "01234567"
static const char *const START[] = {"abc", EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT, EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT "\n", NULL};
static const cap_judge JUDGE = {.symbol = "sha256", .work = work, .units = 1, .answer = answer, .start = START};
const cap_judge *capsule_judge(void) { return &JUDGE; }
