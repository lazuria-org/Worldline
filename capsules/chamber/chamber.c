#include <stdint.h>

static int count(const char *s, uint64_t *value) {
  uint64_t n = 0;
  if (!*s) return 0;
  for (; *s; s++) {
    unsigned digit = (unsigned)(*s - '0');
    if (digit > 9) return 0;
    n = 10 * n + digit;
    if (n > UINT32_MAX) return 0;
  }
  *value = n;
  return 1;
}

int main(int argc, char **argv) {
  uint64_t v[7];
  if (argc != 8) return 2;
  for (int i = 0; i < 7; i++)
    if (!count(argv[i + 1], &v[i])) return 2;
  return v[0] + v[1] != v[2] + v[3] + v[4] + v[5] + v[6];
}
