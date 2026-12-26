/* capc-unwind: 10 */
/* Any text of up to 8 bytes, and an arena of any size up to 64 with any part used. `exit` ends a path. */
extern size_t any(void);
int main(void) {
  const size_t n = any();
  __CPROVER_assume(n <= 8);
  char text[8];
  str s = {text, n};
  str_number(&s);
  __CPROVER_assert(s.p >= text && s.p + s.n == text + n, "what is left is the end of the text");
  if (n) {
    char first = text[0];
    if (first >= '0' && first <= '9') __CPROVER_assert(s.n < n, "a number that is there is taken");
  }

  char memory[64];
  arena a = {memory, any(), any()};
  __CPROVER_assume(a.size <= 64 && a.used <= a.size);
  const size_t before = a.used, asked = any(), more = any();
  char *piece = arena_take(&a, asked);
  __CPROVER_assert(piece >= memory + before && (piece - memory) % 16 == 0, "a piece starts after the last, aligned");
  __CPROVER_assert(asked <= a.size && (size_t)(piece - memory) + asked == a.used && a.used <= a.size, "a piece ends inside the arena");
  __CPROVER_assert(arena_more(&a, more) == piece + asked && a.used <= a.size, "more is right after, and inside");
}
