/* capc-unwind: 10 */
/* A single arbitrary length-prefixed frame in a buffer of up to 64 bytes.
 * Bad lengths must stop the process before advancing outside the input. */
extern size_t any(void);
int main(void) {
  char bytes[64];
  size_t n = any();
  __CPROVER_assume(n <= sizeof bytes);
  str stream = {bytes, n};
  str frame = take(&stream);
  __CPROVER_assert(frame.n > 0 && frame.n <= 60 && frame.p == bytes + 4, "frame within buffer");
  __CPROVER_assert(stream.p == frame.p + frame.n && stream.p + stream.n == bytes + n, "suffix intact");
}
