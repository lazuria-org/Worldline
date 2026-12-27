/* suite MOMENTS EXPECTED FIRST SECOND
 * Check a b1.7.3 consumer's projection in two fresh JVMs against reviewed rows.
 * The four files are immutable for the run. Input and result rows have the
 * same strictly increasing ASCII identifiers. Expected rows name their input
 * digest. Both JVM traces must also name it and carry an accurate line count.
 * Returns 0 for exact agreement, 1 for a repeatable difference, 2 otherwise.
 * This judges a consumer projection only. It cannot certify game fidelity. */
