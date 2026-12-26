/* What every capsule shares: slices of bytes and arenas. No capsule gets memory in any other way. */
#ifndef WL_BASE_H
#define WL_BASE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct { const char *p; size_t n; } str; /* borrowed bytes, not terminated; p is never NULL */
#define S(literal) ((str){literal, sizeof(literal) - 1})
#define STR_ARG(s) (int)(s).n, (s).p /* for %.*s */

typedef struct { int32_t x, y, z; } spot; /* a place in a world, in whole blocks */

static inline int larger(int a, int b) { return a > b ? a : b; }

static inline bool str_eq(str a, str b) { return a.n == b.n && memcmp(a.p, b.p, a.n) == 0; }
static inline bool str_starts(str a, str b) { return a.n >= b.n && memcmp(a.p, b.p, b.n) == 0; }

/* Takes the next whole number out of a text, or 0 when there is none left. It wraps when it does not fit. */
static inline int64_t str_number(str *s) {
  uint64_t v = 0;
  size_t i = 0;
  while (i < s->n && (unsigned)(s->p[i] - '0') > 9) i++;
  const bool minus = i > 0 && i < s->n && s->p[i - 1] == '-';
  for (; i < s->n && (unsigned)(s->p[i] - '0') <= 9; i++) v = v * 10 + (uint64_t)(s->p[i] - '0');
  *s = (str){s->p + i, s->n - i};
  return (int64_t)(minus ? 0 - v : v);
}

/* Memory that a caller lends. Nobody gives a piece of it back: it is all used again, or lasts as long as the program. */
typedef struct { char *base; size_t used, size; } arena;
arena arena_new(size_t reserve);      /* reserved now, paid for only when touched */
void *arena_take(arena *a, size_t n); /* 16-byte aligned; ends the program when full */
char *arena_more(arena *a, size_t n); /* the n bytes right after the last ones, to grow a text */
str arena_str(arena *a, const char *fmt, ...) __attribute__((format(printf, 2, 3)));

_Noreturn void die(const char *fmt, ...) __attribute__((format(printf, 1, 2))); /* says why, exit code 2 */
#endif
