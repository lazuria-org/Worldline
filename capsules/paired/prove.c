/* capc-unwind: 100 */
/* Every client prefix of up to 96 bytes through the same parser as live runs.
 * The JVM, clock and process management are external to this proof. */
extern size_t any(void);
int main(void) {
  char bytes[96];
  size_t n = any();
  __CPROVER_assume(n <= sizeof bytes);
  str script;
  if (!whole_client((str){bytes, n}, &script)) {
    __CPROVER_assert(script.p == bytes + 22 && script.n == 64 && n >= 93, "script in client frame");
    __CPROVER_assert(bytes[n - 1] == '\n', "terminated client trace");
  }
}
