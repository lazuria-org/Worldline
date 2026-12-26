/* replay forward|reverse TABLE  writes one little-endian frame per question.
 * replay check TABLE ID FORWARD REVERSE  checks two complete, independent runs.
 * TABLE is a nonempty sequence of unique printable ASCII requests, a tab, the
 * lowercase SHA-256 of the official response, and LF. At most 65536 requests of 65535 bytes each.
 * An @ prefix encodes a request as pairs of lowercase hex digits. @ alone is empty.
 * The first frame of each run is the same nonempty identity ID. Other frames
 * are answers in the requested order. All views borrow process-lifetime mappings.
 * Exit 0 on success, 1 on a stable difference, 2 on missing or unstable evidence. */
