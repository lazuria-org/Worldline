/* paired client|server DRIVER SCRIPT in a new scratch directory.
 * Invoke DRIVER SIDE SCRIPT OUTPUT in original, loader, loader, original order.
 * SIDE is original or loader. Record elapsed microseconds and peak child RSS in KiB.
 * 0 = four matching complete observations, 1 = stable divergence, 2 = unresolved.
 * Inputs are immutable paths. No timing is accepted for an invalid experiment. */
