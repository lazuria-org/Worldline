/* capc-unwind: 100 */
/* All lockstep prefixes through the first complete three-line trace and a
 * one-byte observation. A successful result always borrows exactly its script. */
extern size_t any(void);
int main(void) {
  char bytes[98];
  size_t n = any();
  __CPROVER_assume(n <= sizeof bytes);
  str script;
  if (!whole((str){bytes, n}, &script)) {
    __CPROVER_assert(script.p == bytes + 24 && script.n == 64 && n >= 95, "script in frame");
    __CPROVER_assert(bytes[n - 1] == '\n', "terminated trace");
  }
}
