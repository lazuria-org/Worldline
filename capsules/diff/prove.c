/* capc-unwind: 18 */
/* All byte strings of length 0..16 through the first token split. */
extern size_t any(void);
int main(void) {
  char bytes[16];
  size_t n = any();
  __CPROVER_assume(n <= sizeof bytes);
  str head, rest;
  if (split_once((str){bytes, n}, &head, &rest)) {
    __CPROVER_assert(head.p == bytes && head.n < n, "first token in bounds");
    __CPROVER_assert(rest.p > head.p + head.n && rest.p + rest.n == bytes + n, "suffix in bounds");
  }
}
