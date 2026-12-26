#include "capsule.h"

static double clamped(double v) { return v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v; }

static biome biome_of(double warm, double wet) { /* the game rounds both down to one of 64 steps */
  const float t = (float)(int)(warm * 63.0) / 63.0f, h = (float)(int)(wet * 63.0) / 63.0f * t;
  if (h < 0.2f) return t < 0.5f ? TUNDRA : t < 0.95f ? SAVANNA : DESERT;
  if (h > 0.5f && t < 0.7f) return SWAMPLAND;
  if (t < 0.5f) return TAIGA;
  if (t < 0.97f) return h < 0.35f ? SHRUBLAND : FOREST;
  return h < 0.45f ? PLAINS : h < 0.9f ? SEASONAL_FOREST : RAINFOREST;
}

void climate_make(climate *c, int64_t seed) {
  java_random warmth = random_from((int64_t)((uint64_t)seed * 9871)), wetness = random_from((int64_t)((uint64_t)seed * 39811)), detail = random_from((int64_t)((uint64_t)seed * 543321));
  noise_make(c->warmth, 4, &warmth), noise_make(c->wetness, 4, &wetness), noise_make(c->detail, 2, &detail);
}

void climate_area(const climate *c, int x, int z, int side, weather *out) {
  double detail[256];
  noise_flat(c->warmth, 4, x, z, side, (double)0.025f, 0.25, out->warm);
  noise_flat(c->wetness, 4, x, z, side, (double)0.05f, 1.0 / 3.0, out->wet);
  noise_flat(c->detail, 2, x, z, side, 0.25, 0.5882352941176471, detail);
  for (int i = 0; i < side * side; i++) {
    const double d = detail[i] * 1.1 + 0.5, cold = 1.0 - ((out->warm[i] * 0.15 + 0.7) * (1.0 - 0.01) + d * 0.01);
    out->warm[i] = clamped(1.0 - cold * cold);
    out->wet[i] = clamped((out->wet[i] * 0.15 + 0.5) * (1.0 - 0.002) + d * 0.002);
    out->is[i] = biome_of(out->warm[i], out->wet[i]);
  }
}
