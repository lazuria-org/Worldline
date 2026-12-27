#include "../file/capsule.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

/* Preserve the exact order of draws, including rejected words. */
enum { N = 624 };
typedef struct { uint32_t w[N]; int pos; } draw;
typedef struct { int *kinds, *solid, n, solids; } palette;

static uint32_t mix(uint32_t x) { return x ^ (x >> 30); }

static void seed(draw *d, int64_t value) {
  uint64_t x = value < 0 ? 0 - (uint64_t)value : (uint64_t)value;
  uint32_t key[] = {(uint32_t)x, (uint32_t)(x >> 32)};
  uint32_t *w = d->w;
  w[0] = 19650218;
  for (uint32_t i = 1; i < N; i++) w[i] = 1812433253u * mix(w[i-1]) + i;
  uint32_t i = 1;
  for (uint32_t k = 0; k < 2 * N - 1; k++) {
    uint32_t j = key[1] ? k % 2 : 0;
    if (k < N) w[i] = (w[i] ^ mix(w[i-1]) * 1664525u) + key[j] + j;
    else w[i] = (w[i] ^ mix(w[i-1]) * 1566083941u) - i;
    if (++i == N) w[0] = w[N-1], i = 1;
  }
  w[0] = 0x80000000u;
  d->pos = N;
}

static uint32_t word(draw *d) {
  if (d->pos == N) {
    for (int i = 0; i < N; i++) {
      uint32_t y = (d->w[i] & 0x80000000u) | (d->w[(i+1)%N] & 0x7fffffffu);
      d->w[i] = d->w[(i+397)%N] ^ (y >> 1) ^ ((y & 1) * 0x9908b0dfu);
    }
    d->pos = 0;
  }
  uint32_t n = d->w[d->pos++];
  n ^= n >> 11;
  n ^= (n << 7) & 0x9d2c5680u;
  n ^= (n << 15) & 0xefc60000u;
  return n ^ (n >> 18);
}

static int below(draw *d, int n) {
  int r;
  do r = (int)(word(d) >> __builtin_clz((unsigned)n)); while (r >= n);
  return r;
}

static bool chance(draw *d, double p) {
  const uint32_t first = word(d) >> 5;
  const uint32_t second = word(d) >> 6;
  return (first * 67108864.0 + second) / 9007199254740992.0 < p;
}

static int decimal(str *s) {
  if (!s->n || (unsigned)(s->p[0] - '0') > 9) die("expected decimal");
  int64_t value = 0;
  do {
    value = value * 10 + s->p[0] - '0';
    if (value > INT_MAX) die("palette overflow");
    s->p++, s->n--;
  } while (s->n && (unsigned)(s->p[0] - '0') <= 9);
  return (int)value;
}

static palette read_palette(const char *path) {
  file f = file_map(path);
  str s = f.text;
  if (!f.ok || s.n > INT_MAX) die("cannot read palette");
  while (s.n && (unsigned char)*s.p <= ' ') s.p++, s.n--;
  while (s.n && (unsigned char)s.p[s.n-1] <= ' ') s.n--;
  const size_t bytes = (s.n / 4 + 1) * sizeof(int);
  arena a = arena_new(2 * bytes + 64);
  palette p = {arena_take(&a, bytes), arena_take(&a, bytes), 0, 0};
  for (;;) {
    int id = decimal(&s);
    if (!s.n || *s.p != ':') die("expected colon");
    s.p++, s.n--;
    int kinds = decimal(&s);
    if (kinds < 1 || kinds > 16) die("invalid kinds");
    if (id == 1 || id == 2 || id == 3 || id == 4 || id == 5 || id == 24 || id == 87) p.solid[p.solids++] = p.n;
    p.kinds[p.n++] = kinds;
    if (!s.n) break;
    if (*s.p != ' ') die("expected space");
    s.p++, s.n--;
  }
  if (!p.solids) p.solid[p.solids++] = p.n - 1;
  file_unmap(f);
  return p;
}

static void near(FILE *out, draw *d, int *centre, int radius) {
  for (int i = 0; i < 3; i++) fprintf(out, "%s%d", i ? " " : "", centre[i] + below(d, 2 * radius + 1) - radius);
}

static void block(FILE *out, draw *d, palette p) {
  int i = below(d, p.n);
  fprintf(out, "%d %d", i, chance(d, .7) ? below(d, p.kinds[i]) : 0);
}

static void generate(FILE *out, draw *d, palette p) {
  int c[3];
  c[0] = below(d, 16);
  c[1] = 8 + below(d, 92);
  c[2] = below(d, 16);
  if (chance(d, .15)) {
    c[0] = ((int[]){-32,-17,0,15,47})[below(d, 5)];
    c[1] = ((int[]){1,2,125,127})[below(d, 4)];
    c[2] = ((int[]){-32,0,47})[below(d, 3)];
  }
  fprintf(out, "w%d", below(d, 198) - 99);
  fprintf(out, " %d", below(d, 65536));
  if (chance(d, .5)) {
    fprintf(out, "y%d", below(d, 24000));
    for (int j = 0; j < 2; j++) {
      fprintf(out, " %d", below(d, 2));
      fprintf(out, " %d", below(d, 300));
    }
  }
  if (chance(d, .85)) {
    fprintf(out, "f-32 0 -32 79 %d", larger(0, c[1] - 1 - below(d, 3)));
    fprintf(out, " 79 %d 0", p.solid[below(d, p.solids)]);
  }
  for (int i = below(d, 6); i > 0; i--) {
    fputc('f', out);
    near(out, d, c, 4);
    fputc(' ', out);
    fprintf(out, "%d ", below(d, 6));
    fprintf(out, "%d ", below(d, 4));
    fprintf(out, "%d ", below(d, 6));
    block(out, d, p);
  }
  fputc('l', out);
  for (int i = below(d, 5) / 2; i > 0; i--) {
    fputc('a', out);
    near(out, d, c, 8);
  }
  for (int i = 2 + below(d, 13); i > 0; i--) {
    char op = "pppqqmuut"[below(d, 9)];
    fputc(op, out);
    if (op == 't') fprintf(out, "%d", ((int[]){1,2,5,11,20})[below(d, 5)]);
    else {
      near(out, d, c, op == 'u' ? 2 : 4);
      if (op != 'u') fputc(' ', out);
      if (op == 'p') block(out, d, p);
      if (op == 'q') fprintf(out, "%d", below(d, p.n));
      if (op == 'm') fprintf(out, "%d", below(d, 16));
    }
  }
  fprintf(out, "t%d", ((int[]){1,3,12,40})[below(d, 4)]);
}

static int64_t integer(const char *s) {
  char *end;
  errno = 0;
#ifdef _WIN32
#define READ_NUMBER strtoll
#else
#define READ_NUMBER strtol
#endif
  int64_t n = READ_NUMBER(s, &end, 10);
  if (errno || end == s || *end || (unsigned char)*s <= ' ') die("invalid integer");
  return n;
}

static FILE *create(const char *directory, bool kept, size_t index) {
  char path[4096];
  int n = snprintf(path, sizeof path, kept ? "%s/kept%03zu" : "%s/%05zu", directory, index);
  if (n < 0 || (size_t)n >= sizeof path) die("output path too long");
  FILE *out = fopen(path, "wbx");
  if (!out) die("cannot create %s", path);
  return out;
}

static void finish(FILE *out) {
  if (ferror(out) || fclose(out)) die("could not write question");
}

static str frame(str *s) {
  if (s->n < 4) die("short frame");
  uint32_t n = 0;
  for (int i = 0; i < 4; i++) n |= (uint32_t)(unsigned char)s->p[i] << (8 * i);
  if (n > 64u * 1024 * 1024 || n > s->n - 4) die("invalid length");
  str value = {s->p + 4, n};
  *s = (str){value.p + n, s->n - n - 4};
  return value;
}

static void unpack(const char *path, const char *out) {
  file f = file_map(path);
  if (!f.ok) die("cannot read cases");
  for (int pass = 0; pass < 2; pass++) {
    str in = f.text;
    frame(&in);
    size_t i = 0;
    while (in.n) {
      str question = frame(&in);
      frame(&in);
      if (pass) {
        FILE *to = create(out, true, i++);
        fwrite(question.p, 1, question.n, to);
        finish(to);
      }
    }
  }
}

static void sample(draw *d, int64_t n, int64_t count) {
  int pool[54];
  if (n < 0 || n > 54 || count < 0 || count > n) die("invalid sample");
  for (int i = 0; i < n; i++) pool[i] = i;
  for (int i = 0; i < count; i++) {
    int j;
    if (n <= 21 || count > 5) {
      j = below(d, (int)n - i);
      printf("%d\n", pool[j]);
      pool[j] = pool[n-i-1];
    } else {
      do j = below(d, (int)n); while (pool[j] < 0);
      printf("%d\n", j);
      pool[j] = -1;
    }
  }
  if (fflush(stdout) || ferror(stdout)) die("could not write indices");
}

#ifdef _WIN32
#include "../base/platform.h"
#endif
int main(int argc, char **argv) {
#ifdef _WIN32
  binary_output();
#endif
  draw d;
  if (argc == 4 && !strcmp(argv[1], "unpack")) unpack(argv[2], argv[3]);
  else if (argc == 5 && !strcmp(argv[1], "sample")) {
    seed(&d, integer(argv[4]));
    sample(&d, integer(argv[2]), integer(argv[3]));
  } else if (argc == 6 && !strcmp(argv[1], "situations")) {
    palette p = read_palette(argv[2]);
    int64_t count = integer(argv[3]), start = integer(argv[4]), first = 0;
    if (count < 0 || count > INT_MAX) die("invalid count");
    if (count && (__builtin_mul_overflow(start, 1000003L, &first) || first > INT64_MAX - (count - 1))) die("seed overflow");
    for (int64_t i = 0; i < count; i++) {
      FILE *out = create(argv[5], false, (size_t)i);
      seed(&d, first + i);
      generate(out, &d, p);
      finish(out);
    }
  } else die("expected situations, sample or unpack");
  return 0;
}
