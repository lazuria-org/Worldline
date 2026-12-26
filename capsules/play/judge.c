/* Judge of `play`. The situations are those of `play`, and the official server plays them too. */
#include "capsule.h"
#include "../sand/capsule.h"
#include "../redstone_ore/capsule.h"
#include "../snow/capsule.h"
#include "../flower/capsule.h"
#include <capsule_c/judge.h>

#define PALETTE "0:1 1:1 12:1 73:1 74:1 78:8 3:1 89:1 35:16 37:1"

PLAY_ANSWERS("w1 1f-32 0 -32 79 60 79 1 0lp8 70 8 2 0t9", "sand", "redstone_ore", "snow", "flower")

/* An answer that does not fit where it goes ends the program. */
static void starve(cap_fn subject, int step) {
  static world w;
  const size_t room = (size_t)step * 48;
  arena little = {cap_fence(room) - room, 0, room};
  (void)subject, ((__typeof__(play) *)cap_symbol("play"))(&w, know, PALETTE, S("w1 1f-32 0 -32 79 60 79 1 0lt2"), &little);
}

static const cap_judge JUDGE = {.symbol = "play", .work = work, .units = 1, .answer = answer, .starve = starve, .steps = 6};
const cap_judge *capsule_judge(void) { return &JUDGE; }
