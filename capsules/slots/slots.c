#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

enum { ACTIVE = 27 + 36, CURSOR = ACTIVE + 4, SLOTS = CURSOR + 1, LIMIT = 64 };
typedef struct { unsigned kind, count, meta; } stack;

static bool number(const char **text, unsigned *out) {
  const char *p = *text;
  unsigned value = 0;
  do {
    unsigned digit = (unsigned)(*p - '0');
    if (digit > 9) return false;
    value = value * 10 + digit;
    if (value > 65535) return false;
    p++;
  } while (*p >= '0' && *p <= '9');
  *text = p;
  *out = value;
  return true;
}

static bool read_stack(const char *s, stack *item) {
  if (!strcmp(s, "-")) return true;
  return number(&s, &item->kind) && item->kind && *s++ == ':' &&
         number(&s, &item->count) && item->count && item->count <= LIMIT && *s++ == ':' &&
         number(&s, &item->meta) && !*s;
}

static void click(stack *slot, stack *hand, bool right) {
  if (!hand->count) {
    *hand = *slot;
    if (right) hand->count = (hand->count + 1) / 2;
    slot->count -= hand->count;
  } else if (slot->count && (slot->kind != hand->kind || slot->meta != hand->meta)) {
    stack old = *slot;
    *slot = *hand;
    *hand = old;
  } else {
    unsigned moved = right ? 1 : hand->count;
    if (moved > LIMIT - slot->count) moved = LIMIT - slot->count;
    slot->kind = hand->kind;
    slot->meta = hand->meta;
    slot->count += moved;
    hand->count -= moved;
  }
}

int main(int argc, char **argv) {
#ifdef _WIN32
  /* The observed record ends in LF on every platform. */
  const bool ready = _setmode(_fileno(stdout), _O_BINARY) >= 0;
#else
  const bool ready = true;
#endif
  stack inventory[SLOTS] = {0};
  if (!ready || argc != 3 + SLOTS) return 2;
  bool right = !strcmp(argv[1], "right");
  if (!right && strcmp(argv[1], "left")) return 2;
  const char *s = argv[2];
  unsigned index;
  if (!number(&s, &index) || *s || index >= ACTIVE) return 2;
  for (int i = 0; i < SLOTS; i++)
    if (!read_stack(argv[i+3], &inventory[i])) return 2;
  click(&inventory[index], &inventory[CURSOR], right);
  for (int i = 0; i < SLOTS; i++) {
    stack item = inventory[i];
    if (item.count) printf("%u:%u:%u", item.kind, item.count, item.meta);
    else putc('-', stdout);
    putc(i == CURSOR ? '\n' : ',', stdout);
  }
  return fflush(stdout) || ferror(stdout) ? 2 : 0;
}
