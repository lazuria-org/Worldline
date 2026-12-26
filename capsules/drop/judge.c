/* Judge of `drop`. A flower that breaks drops one. The situations are those of `play`, and the official server plays them too. */
#include "capsule.h"
#include "../flower/capsule.h"
#include "../play/capsule.h"
#include <capsule_c/judge.h>

#define PALETTE "0:1 37:1 3:1 89:1"

PLAY_JUDGE("drop_item", "w1 1f0 0 0 15 60 15 1 0lp8 61 8 3 0a8 61 8t99", "flower")
