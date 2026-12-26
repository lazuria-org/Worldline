/* Any number at all, and what is not one: infinities, NaN. The table itself is left as it is. */
extern double any(void);
extern float any_angle(void);
int main(void) {
  static sines s;
  const double v = any();
  const int32_t whole = java_int(v), down = floor_int(v);
  __CPROVER_assert(v == v || whole == 0, "what is not a number is 0");
  if (v > -2147483648.0 && v < 2147483647.0) {
    __CPROVER_assert(whole <= v ? v - whole < 1.0 : whole - v < 1.0, "whole is less than 1 away");
    __CPROVER_assert(down <= v && v < down + 1.0, "down is the whole number just below");
  }
  sine(&s, any_angle()), cosine(&s, any_angle());
}
