/* Judge of `cells`. Sand asks for updates, a flower is told and falls apart, the rest is lit and dug. The situations are those of `play`, and the official server plays them too. */
#include "capsule.h"
#include "../sand/capsule.h"
#include "../redstone_ore/capsule.h"
#include "../flower/capsule.h"
#include "../play/capsule.h"
#include <capsule_c/judge.h>

#define PALETTE "0:1 1:1 12:1 20:1 89:1 30:1 35:16 73:1 74:1 37:1 3:1"

PLAY_JUDGE("world_make", "w1 1f-32 0 -32 79 60 79 1 0f0 61 0 30 9 0 1 0f0 50 4 20 0 20 4 0f0 51 4 20 3 20 0 0lp8 70 8 4 0p20 61 20 1 0q8 70 8 0p9 55 9 4 0t2", "sand", "redstone_ore", "flower")
