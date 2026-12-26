/* Changes that make sense for any text of lines and words. A NUL ends a part of the situation. */
#ifndef ECHO_TEXT_H
#define ECHO_TEXT_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static inline uint64_t echo_random(uint64_t *s) { /* splitmix64 */
  uint64_t z = (*s += 0x9e3779b97f4a7c15u);
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9u, z = (z ^ (z >> 27)) * 0x94d049bb133111ebu;
  return z ^ (z >> 31);
}

/* A byte, a word with the space before it, or a line with its end, somewhere in the text. */
static inline void echo_piece(uint64_t *random, const char *s, size_t n, size_t *from, size_t *to) {
  size_t a = echo_random(random) % n, b = a + 1;
  const int kind = (int)(echo_random(random) % 3);
  if (kind == 1) {
    while (a > 0 && s[a] > ' ') a--;
    while (b < n && s[b] > ' ') b++;
  } else if (kind == 2) {
    while (a > 0 && s[a - 1] != '\n' && s[a - 1]) a--;
    while (b < n && s[b - 1] != '\n' && s[b]) b++;
  }
  *from = a, *to = b;
}

/* One change: a piece is removed, or takes the place of another, or enters elsewhere; or a byte that text
 * formats care about enters or takes a place. */
static inline size_t echo_text(uint64_t *random, char *s, size_t n, size_t room) {
  static const char SPECIAL[] = " \t\n\r=-:.019a";
  char piece[512];
  size_t from, to, a, b, size = 0;
  if (!n) return 0;
  echo_piece(random, s, n, &from, &to);
  const int change = (int)(echo_random(random) % 5);
  if (change == 1 || change == 2) echo_piece(random, s, n, &a, &b), size = b - a < sizeof piece ? b - a : sizeof piece, memcpy(piece, s + a, size);
  if (change >= 3) piece[0] = SPECIAL[echo_random(random) % (sizeof SPECIAL - 1)], size = 1;
  if (change == 2 || change == 4) to = from;
  if (n - (to - from) + size > room) return n;
  memmove(s + from + size, s + to, n - to), memcpy(s + from, piece, size);
  return n - (to - from) + size;
}
#endif
