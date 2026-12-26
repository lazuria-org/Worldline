/* Where do two lockstep traces part? */
#ifndef WL_DIFF_H
#define WL_DIFF_H
#include "../base/capsule.h"

/* The `worldline-diff 2` report of two traces, byte for byte what Worldline 2 prints. `matched` receives the
 * answer. The report lives in `a`, which must have room for it and for a copy of a trace that has "\r". */
str diff(arena *a, str expected_label, str expected, str actual_label, str actual, bool *matched);
#endif
