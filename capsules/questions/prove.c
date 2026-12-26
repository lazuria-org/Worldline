/* capc-unwind: 10 */
/* All possible length headers and payloads in a 64-byte frame buffer.
 * Empty frames are valid. A returned view and the tail partition the bytes. */
extern size_t any(void);
int main(void) {
  char bytes[64];
  size_t n = any();
  __CPROVER_assume(n <= sizeof bytes);
  str stream = {bytes, n};
  str part = frame(&stream);
  __CPROVER_assert(part.n <= 60 && part.p == bytes + 4, "payload in frame");
  __CPROVER_assert(stream.p == part.p + part.n && stream.p + stream.n == bytes + n, "tail intact");
}
