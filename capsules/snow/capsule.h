/* A layer of snow lies on what is solid, and melts near light. */
#ifndef WL_SNOW_H
#define WL_SNOW_H
#include "../cells/capsule.h"
void snow(world *w); /* teaches a world these blocks */
bool snow_lies_on(const world *w, spot below);
#endif
