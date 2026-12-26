/* capc-unwind: 14 */
/* All byte strings of up to 12 bytes, enough for any uint32 decimal and
 * the next digit. A successful parse fits, a rejected parse leaves output alone. */
int main(void) {
  char input[13];
  input[12] = 0;
  uint64_t value = UINT64_MAX;
  int parsed = count(input, &value);
  __CPROVER_assert(parsed ? value <= UINT32_MAX : value == UINT64_MAX, "bounded or rejected");
  __CPROVER_assert(!parsed || *input, "no empty count");
}
