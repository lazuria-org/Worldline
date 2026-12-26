/* capc-unwind: 5 */
/* One octave with any table, read at any place, even one that is not a number: no table is read outside. How the table is
 * shuffled is not here: it draws from `random_int`, which has its own proof. */
extern double any(void);
extern int which(void);
int main(void) {
  static octave o;
  static double out[4];
  __CPROVER_havoc_object(&o);
  const axis a = place(any());
  __CPROVER_assert(a.cell >= 0 && a.cell < 256, "a cell is in the table");
  const lattice level = {{any(), any(), any()}, {any(), any(), any()}, {1, 1, 1}}, solid = {{any(), any(), any()}, {any(), any(), any()}, {1, 2, 1}};
  const int one = which();
  if (one == 0) noise_field(&o, 1, &level, out);
  else if (one == 1) noise_field(&o, 1, &solid, out);
  else noise_flat(&o, 1, any(), any(), 1, any(), any(), out);
}
