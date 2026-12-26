/* latency PERCENT REFERENCE CANDIDATE [REFERENCE CANDIDATE]...
 * Three or more independent observation pairs, in common nonnegative units up to 10^15.
 * Accept only if the entire candidate range fits even the tightest reference plus
 * the integer allowance (0..1000 percent). Reject only if no observation fits
 * even the most generous limit. Overlap or bad data is inconclusive.
 * Exit 0 pass, 1 regression, 2 inconclusive. No input storage retained. */
