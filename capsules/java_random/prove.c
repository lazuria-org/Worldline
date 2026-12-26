/* Any state and any bound. The loop of `random_int` is not here: how many draws it takes has no limit, only odds. */
extern uint64_t any(void);
extern uint32_t any_small(void);
int main(void) {
  java_random r = random_from((int64_t)any());
  __CPROVER_assert(r.state >> 48 == 0, "a seed gives a state of 48 bits");
  r.state = any();
  const uint32_t drawn = (uint32_t)bits(&r, 31), n = any_small();
  __CPROVER_assert(r.state >> 48 == 0, "a draw leaves a state of 48 bits");
  __CPROVER_assert(drawn < 0x80000000u, "31 bits are never negative");
  __CPROVER_assume(n > 0 && n < 0x80000000u);
  const int32_t v = below(drawn, n);
  __CPROVER_assert(v == -1 || (v >= 0 && (uint32_t)v < n), "a whole number is below its bound");
  random_long(&r);
  const float f = random_float(&r);
  __CPROVER_assert(f >= 0.0f && f < 1.0f, "a float is from 0 to just below 1");
  const double d = random_double(&r);
  __CPROVER_assert(d >= 0.0 && d < 1.0, "a double is from 0 to just below 1");
}
