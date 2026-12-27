/* capc-unwind: 10 */
/* Only the identifier ordering primitive, for arbitrary strings up to 8 bytes. */
extern size_t any(void);
int main(void) {
  char x[8], y[8];
  size_t n = any(), m = any();
  __CPROVER_assume(n <= 8 && m <= 8);
  str a = {x, n}, b = {y, m};
  __CPROVER_assert(!(after(a, b) && after(b, a)), "strict order");
  __CPROVER_assert((after(a, b) || after(b, a)) == !str_eq(a, b), "equal keys stay together");
}
