#include "capsule.h"

static str last_line(str t) { /* of a text that ends in a newline */
  size_t from = t.n - 1;
  while (from && t.p[from - 1] != '\n') from--;
  return (str){t.p + from, t.n - 1 - from};
}

static bool number(str s, size_t *n) {
  *n = 0;
  if (!s.n || s.n > 18) return false;
  for (size_t i = 0; i < s.n; i++) {
    if (s.p[i] < '0' || s.p[i] > '9') return false;
    *n = *n * 10 + (size_t)(s.p[i] - '0');
  }
  return true;
}

const char *whole_body(str t, str *script) {
  enum { HASH = 64, MIN_BODY = 78 }; /* script, its digest and LF, then at least end N and LF */
  size_t said, lines = 1;
  if (!str_starts(t, S("script ")) || t.n < 7 + HASH + 1 || t.p[7 + HASH] != '\n') return "it does not name its script";
  if (t.p[t.n - 1] != '\n') return "the last line has no end";
  const str last = last_line(t);
  if (t.n < MIN_BODY || !str_starts(last, S("end ")) || !number((str){last.p + 4, last.n - 4}, &said)) return "no `end` line: the run was cut short";
  for (size_t i = 0; i < t.n; i++) lines += t.p[i] == '\n';
  if (said != lines) return "the `end` line counts other lines";
  *script = (str){t.p + 7, HASH};
  return NULL;
}

const char *whole(str t, str *script) {
  if (!str_starts(t, S("lockstep-trace ")) || t.n < 17 || t.p[15] < '1' || t.p[15] > '4' || t.p[16] != '\n')
    return "not a lockstep-trace 1 to 4";
  return whole_body((str){t.p + 17, t.n - 17}, script);
}
