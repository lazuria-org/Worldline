/* Does a trace match the frozen evidence of its case? */
#ifndef WL_SEALED_H
#define WL_SEALED_H
#include "../base/capsule.h"

typedef enum { SEAL_UNRESOLVED, SEAL_MATCHES, SEAL_DIFFERS } seal;

/* `frozen` starts with the 64 hex digits of the trace the original game gave. `why` says what is wrong, or is NULL. */
seal sealed(str script, str frozen, str trace, const char **why);
#endif
