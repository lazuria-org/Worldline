/* The two noises the terrain is made of. Each is a sum of octaves, and an octave is a shuffled table and a displacement. */
#ifndef WL_NOISE_H
#define WL_NOISE_H
#include "../java_random/capsule.h"
typedef struct { double x, y, z; uint8_t order[512]; } octave;
typedef struct { double at[3], step[3]; int size[3]; } lattice; /* x, y, z; a field lists y fastest, then z, then x */

void noise_make(octave *o, int count, java_random *r);
void noise_field(const octave *o, int count, const lattice *g, double *out);

/* The noise of the climate: flat, `side` by `side`, z fastest. Each octave is `spread` times as wide as the one before. */
void noise_flat(const octave *o, int count, double x, double z, int side, double step, double spread, double *out);
#endif
