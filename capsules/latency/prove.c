/* capc-unwind: 3 */
/* All ranges with zero tolerance. Nonzero percentages use the external judge. */
extern uint64_t any(void);
int main(void) {
  range a = {any(), any()}, b = {any(), any()};
  __CPROVER_assume(a.low <= a.high && a.high <= LIMIT);
  __CPROVER_assume(b.low <= b.high && b.high <= LIMIT);
  int v = verdict(a, b, 0);
  __CPROVER_assert((v == 0) == (b.high <= a.low), "all fit");
  __CPROVER_assert((v == 1) == (b.low > a.high), "none fit");
}
