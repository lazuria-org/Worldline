/* SHA-256 of bytes in memory. Uses the CPU's instructions when it has them; both paths agree. */
#ifndef WL_SHA256_H
#define WL_SHA256_H
#include "../base/capsule.h"
typedef struct { char hex[65]; } sha256_hex;
sha256_hex sha256(str bytes);
sha256_hex sha256_portable(str bytes); /* the base version, kept to judge the fast one */
#endif
