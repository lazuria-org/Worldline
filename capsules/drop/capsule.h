/* An item leaves a block that broke: where it appears and how it jumps are drawn. */
#ifndef WL_DROP_H
#define WL_DROP_H
#include "../cells/capsule.h"
void drop_item(world *w, spot s, int id, int damage);
#endif
