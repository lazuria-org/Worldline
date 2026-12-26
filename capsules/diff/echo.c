/* Echo Chamber of `diff`: a situation is the expected trace, a NUL and the actual one. */
#include "capsule.h"
#include "../../include/capsule.h"
#include "../../include/echo_text.h"
#include <stdio.h>
#include <sys/mman.h>

typedef str (*diff_fn)(arena *, str, str, str, str, bool *);
enum { ROOM = 1 << 13 };
static file cases;
static arena lent;
static char *fence; /* the page after the expected trace: the caller put one after the actual one */

static size_t moment(int i, char *out, size_t room) { /* short pairs of cases.bin */
  static size_t at;
  if (!i) at = 0;
  while (at < cases.text.n) {
    str part[3];
    for (int k = 0; k < 3; k++) {
      uint32_t n;
      memcpy(&n, cases.text.p + at, 4), part[k] = (str){cases.text.p + at + 4, n}, at += 4 + (size_t)n;
    }
    if (part[0].n + part[1].n + 1 > room / 4) continue;
    memcpy(out, part[0].p, part[0].n), out[part[0].n] = 0, memcpy(out + part[0].n + 1, part[1].p, part[1].n);
    return part[0].n + 1 + part[1].n;
  }
  return 0;
}

static size_t answer(cap_fn subject, const char *s, size_t n, char *out, size_t room) {
  const char *cut = memchr(s, 0, n);
  const size_t first = cut ? (size_t)(cut - s) : n;
  bool matched = false;
  if (first > ROOM) return 0;
  memcpy(fence - first, s, first), lent.used = 0;
  const str r = ((diff_fn)subject)(&lent, S("left"), (str){fence - first, first}, S("right"), cut ? (str){cut + 1, n - first - 1} : S(""), &matched);
  if (matched != (r.n > 49 && !memcmp(r.p + 49, "MATCH", 5))) return (size_t)snprintf(out, room, "right report, wrong answer");
  memcpy(out, r.p, r.n < room ? r.n : room);
  return r.n < room ? r.n : room;
}

static const cap_echo ECHO = {moment, echo_text, answer};
const cap_echo *capsule_echo(void) {
  char path[600];
  snprintf(path, sizeof path, "%.*s/cases.bin", (int)(strrchr(__FILE__, '/') - __FILE__), __FILE__);
  if (fence) return &ECHO;
  cases = file_map(path), lent = arena_new(1 << 22);
  char *m = mmap(NULL, ROOM + 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (m == MAP_FAILED || mprotect(m + ROOM, 4096, PROT_NONE)) die("no room for the fence");
  fence = m + ROOM;
  return &ECHO;
}
