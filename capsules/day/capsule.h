/* What happens in a world at every tick, in the order of the official server: weather, night, updates that were put off, and
 * the blocks and places that chance picks near players. */
#ifndef WL_DAY_H
#define WL_DAY_H
#include "../cells/capsule.h"
void day_tick(world *w);
#endif
