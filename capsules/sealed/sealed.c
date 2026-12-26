#include "capsule.h"
#include "../sha256/capsule.h"
#include "../whole/capsule.h"

static bool is_hash_of(str bytes, str hash) { return str_starts(hash, (str){sha256(bytes).hex, 64}); }

seal sealed(str script, str frozen, str trace, const char **why) {
  str made_by;
  if (frozen.n < 64) return *why = "the frozen hash is not whole", SEAL_UNRESOLVED;
  if ((*why = whole(trace, &made_by))) return SEAL_DIFFERS;
  if (!is_hash_of(script, made_by)) return *why = "the trace comes from another script", SEAL_DIFFERS;
  if (!is_hash_of(trace, frozen)) return *why = "the trace is not the frozen one", SEAL_DIFFERS;
  return SEAL_MATCHES;
}
