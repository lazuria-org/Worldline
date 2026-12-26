#include "capsule.h"
#include "../java_math/capsule.h"
#include <math.h>

typedef struct { int cell; double in, eased; } axis; /* a coordinate: its cell of the table, how far in, and that eased */

static axis place(double v) {
  const int32_t whole = floor_int(v);
  const double in = v - whole;
  return (axis){whole & 255, in, in * in * in * (in * (in * 6.0 - 15.0) + 10.0)};
}

static double mix(double t, double a, double b) { return a + t * (b - a); }

static double slope(int hash, double x, double y, double z) {
  const int h = hash & 15;
  const double u = h < 8 ? x : y, v = h < 4 ? y : h == 12 || h == 14 ? x : z;
  return ((h & 1) == 0 ? u : -u) + ((h & 2) == 0 ? v : -v);
}

/* When a field is one layer high the game takes a shortcut in one corner, and leaves the height out. */
static double level_slope(int hash, double x, double z) {
  const int h = hash & 15;
  const double u = (h & 8) ? 0.0 * x : x, v = h < 4 ? 0.0 : h == 12 || h == 14 ? x : z;
  return ((h & 1) == 0 ? u : -u) + ((h & 2) == 0 ? v : -v);
}

static void add_level(const octave *o, const lattice *g, double scale, double *out) {
  const uint8_t *p = o->order;
  for (int i = 0; i < g->size[0]; i++) {
    const axis x = place((g->at[0] + i) * (g->step[0] * scale) + o->x);
    for (int k = 0; k < g->size[2]; k++) {
      const axis z = place((g->at[2] + k) * (g->step[2] * scale) + o->z);
      const int a = p[p[x.cell]] + z.cell, b = p[p[x.cell + 1]] + z.cell;
      const double near = mix(x.eased, level_slope(p[a], x.in, z.in), slope(p[b], x.in - 1.0, 0.0, z.in));
      const double far = mix(x.eased, slope(p[a + 1], x.in, 0.0, z.in - 1.0), slope(p[b + 1], x.in - 1.0, 0.0, z.in - 1.0));
      *out++ += mix(z.eased, near, far) * (1.0 / scale);
    }
  }
}

static void add_solid(const octave *o, const lattice *g, double scale, double *out) {
  const uint8_t *p = o->order;
  for (int i = 0; i < g->size[0]; i++) {
    const axis x = place((g->at[0] + i) * (g->step[0] * scale) + o->x);
    for (int k = 0; k < g->size[2]; k++) {
      const axis z = place((g->at[2] + k) * (g->step[2] * scale) + o->z);
      double side[4] = {0};
      for (int j = 0, last = -1; j < g->size[1]; j++) {
        const axis y = place((g->at[1] + j) * (g->step[1] * scale) + o->y);
        if (y.cell != last) { /* the game keeps these for the whole cell, with the height at which it entered it */
          const int a = p[x.cell] + y.cell, b = p[x.cell + 1] + y.cell;
          for (int c = 0; c < 4; c++) {
            const int up = c & 1, back = c >> 1;
            side[c] = mix(x.eased, slope(p[p[a + up] + z.cell + back], x.in, y.in - up, z.in - back), slope(p[p[b + up] + z.cell + back], x.in - 1.0, y.in - up, z.in - back));
          }
          last = y.cell;
        }
        *out++ += mix(z.eased, mix(y.eased, side[0], side[1]), mix(y.eased, side[2], side[3])) * (1.0 / scale);
      }
    }
  }
}

void noise_make(octave *o, int count, java_random *r) {
  for (; count--; o++) {
    o->x = random_double(r) * 256.0, o->y = random_double(r) * 256.0, o->z = random_double(r) * 256.0;
    for (int i = 0; i < 256; i++) o->order[i] = (uint8_t)i;
    for (int i = 0; i < 256; i++) {
      const int other = random_int(r, 256 - i) + i;
      const uint8_t was = o->order[i];
      o->order[i] = o->order[other], o->order[other] = was, o->order[i + 256] = o->order[i];
    }
  }
}

void noise_field(const octave *o, int count, const lattice *g, double *out) {
  double scale = 1.0;
  for (int i = 0; i < g->size[0] * g->size[1] * g->size[2]; i++) out[i] = 0.0;
  for (; count--; o++, scale /= 2.0) (g->size[1] == 1 ? add_level : add_solid)(o, g, scale, out);
}

static double corner(int hash, double x, double y) {
  static const signed char WAY[12][2] = {{1, 1}, {-1, 1}, {1, -1}, {-1, -1}, {1, 0}, {-1, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {0, 1}, {0, -1}};
  const double left = 0.5 - x * x - y * y, square = left * left;
  return left < 0.0 ? 0.0 : square * square * (WAY[hash % 12][0] * x + WAY[hash % 12][1] * y);
}

static int32_t below(double v) { return v > 0.0 ? java_int(v) : (int32_t)((uint32_t)java_int(v) - 1); }

static double triangle(const uint8_t *p, double x, double y) {
  const double root = sqrt(3.0), skew = (x + y) * (0.5 * (root - 1.0)), back = (3.0 - root) / 6.0;
  const int32_t i = below(x + skew), j = below(y + skew);
  const double shift = (double)(int32_t)((uint32_t)i + (uint32_t)j) * back, x0 = x - (i - shift), y0 = y - (j - shift);
  const int right = x0 > y0, a = i & 255, b = j & 255;
  return 70.0 * (corner(p[a + p[b]], x0, y0) + corner(p[a + right + p[b + !right]], x0 - right + back, y0 - !right + back) + corner(p[a + 1 + p[b + 1]], x0 - 1.0 + 2.0 * back, y0 - 1.0 + 2.0 * back));
}

void noise_flat(const octave *o, int count, double x, double z, int side, double step, double spread, double *out) {
  double wide = 1.0, strong = 1.0;
  for (int i = 0; i < side * side; i++) out[i] = 0.0;
  for (; count--; o++, wide *= spread, strong *= 0.5)
    for (int i = 0; i < side * side; i++) out[i] += triangle(o->order, (x + i / side) * (step / 1.5 * wide) + o->x, (z + i % side) * (step / 1.5 * wide) + o->y) * (0.55 / strong);
}
