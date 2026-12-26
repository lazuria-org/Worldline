#include "../base/capsule.h"
#include "../file/capsule.h"
#include "../flower/capsule.h"
#include "../play/capsule.h"
#include "../redstone_ore/capsule.h"
#include "../sand/capsule.h"
#include "../snow/capsule.h"
#include <stdio.h>

static void know(world *w) { sand(w), redstone_ore(w), snow(w), flower(w); }

int main(int argc, char **argv) {
  if (argc < 3) die("usage: tank PALETTE FILE...");
  arena memory = arena_new(sizeof(world) + 4096), said = arena_new((size_t)1 << 32);
  world *const w = arena_take(&memory, sizeof *w);
  bool lost = false;
  for (int i = 2; i < argc; i++) {
    const file f = file_map(argv[i]);
    if (!f.ok) die("cannot read %s", argv[i]);
    said.used = 0;
    const str s = play(w, know, argv[1], f.text, &said);
    lost |= fwrite(s.p, 1, s.n, stdout) != s.n, file_unmap(f);
  }
  if (fflush(stdout) || lost) die("the answers could not be written");
  return 0;
}
