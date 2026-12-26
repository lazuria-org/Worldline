#include <stdint.h>

#define LIMIT UINT64_C(1000000000000000)
typedef struct { uint64_t low, high; } range;

static int number(const char *s, uint64_t *out) {
  uint64_t n = 0;
  if (!*s) return 0;
  while (*s) {
    unsigned digit = (unsigned)(*s++ - '0');
    if (digit > 9) return 0;
    n = n * 10 + digit;
    if (n > LIMIT) return 0;
  }
  *out = n;
  return 1;
}

static void extend(range *r, uint64_t n) {
  if (n < r->low) r->low = n;
  if (n > r->high) r->high = n;
}
static int verdict(range a, range b, uint64_t percent) {
  if (100 * b.high <= (100 + percent) * a.low) return 0;
  if (100 * b.low > (100 + percent) * a.high) return 1;
  return 2;
}
int main(int argc, char **argv) {
  uint64_t percent;
  if (argc < 8 || argc % 2 || !number(argv[1], &percent) || percent > 1000) return 2;
  range a = {LIMIT, 0}, b = {LIMIT, 0};
  for (int i = 2; i < argc; i += 2) {
    uint64_t x, y;
    if (!number(argv[i], &x) || !number(argv[i+1], &y)) return 2;
    extend(&a, x);
    extend(&b, y);
  }
  return verdict(a, b, percent);
}
