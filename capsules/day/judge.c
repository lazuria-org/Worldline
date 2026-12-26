/* Judge of `day`. The situations are those of `play`, and the official server plays them too. */
#include "capsule.h"
#include "../sand/capsule.h"
#include "../redstone_ore/capsule.h"
#include "../snow/capsule.h"
#include "../play/capsule.h"
#include <capsule_c/judge.h>

#define PALETTE "0:1 1:1 78:8 74:1 73:1 12:1 89:1 20:1"

PLAY_JUDGE("day_tick", "w1 1f-32 0 -32 79 60 79 1 0la8 61 8t99", "sand", "redstone_ore", "snow")
