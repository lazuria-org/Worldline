/* Is a lockstep trace whole, and which script made it? */
#ifndef WL_WHOLE_H
#define WL_WHOLE_H
#include "../base/capsule.h"

/* NULL when the trace is whole: a known first line, a `script` line, and a last line `end N` with the right N.
 * Then `script` receives the hash of the script. Otherwise, what is wrong with it. */
const char *whole(str trace, str *script);
/* Validate the remaining bytes after exactly one checked format line, including its LF. */
const char *whole_body(str remaining, str *script);
#endif
