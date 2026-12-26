/* Judge of `file`. */
#include "capsule.h"
#include <capsule_c/judge.h>
#include <stdio.h>

typedef file (*map_fn)(const char *);

static cap_verdict files(cap_fn map, char *why, size_t size) {
  static const char start[] = "/* Judge of `file`. */\n";
  const file mine = ((map_fn)map)(__FILE__), none = ((map_fn)map)("/nowhere/at/all"), folder = ((map_fn)map)("/"), device = ((map_fn)map)("/dev/null"), empty = ((map_fn)map)("/proc/version");
  if (!mine.ok || !str_starts(mine.text, S(start)) || mine.text.p[mine.text.n - 1] != '\n' || mine.text.p[mine.text.n - 2] != '}') return snprintf(why, size, "a file is not all there"), CAP_FAIL;
  if (none.ok || folder.ok || device.ok) return snprintf(why, size, "%s is called a file", none.ok ? "nothing" : folder.ok ? "a folder" : "a device"), CAP_FAIL;
  if (!empty.ok || empty.text.n || !empty.text.p) return snprintf(why, size, "an empty file is not ok and empty"), CAP_FAIL;
  ((void (*)(file))cap_symbol("file_unmap"))(mine), ((void (*)(file))cap_symbol("file_unmap"))(empty);
  return snprintf(why, size, "a file, an empty one, a folder and nothing"), CAP_PASS;
}

/* The RAM-hosted runner is independent of the checkout filesystem. */
static void work(cap_fn subject) {
  const file mapped = ((map_fn)subject)("/proc/self/exe");
  if (!mapped.ok || !str_starts(mapped.text, S("\177ELF"))) __builtin_trap();
  ((void (*)(file))cap_symbol("file_unmap"))(mapped);
}

static const cap_check CHECKS[] = {{"file/right", "Compared", files}};
static const cap_judge JUDGE = {.symbol = "file_map", .checks = CHECKS, .count = 1, .work = work, .units = 1};
const cap_judge *capsule_judge(void) { return &JUDGE; }
