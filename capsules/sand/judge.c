/* Judge of `sand`. The situations are those of `play`, and the official server plays them too. */
#include "capsule.h"
#include "../play/capsule.h"
#include <capsule_c/judge.h>

#define PALETTE "0:1 12:1 13:1 1:1"

PLAY_JUDGE("sand", "w1 1f-32 0 -32 79 60 79 3 0lp8 80 8 1 0p20 80 8 1 0t9", "sand")
