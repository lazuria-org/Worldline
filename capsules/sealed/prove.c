/* capc-unwind: 100 */
/* The smallest framed server case for the script "abc". Vary every byte of
 * the claimed digest and its length. Only its complete exact identity matches. */
extern size_t any(void);
int main(void) {
  const str trace = S("lockstep-trace 1\nscript ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\nend 3\n");
  char supplied[64];
  size_t n = any();
  __CPROVER_assume(n <= sizeof supplied);
  const char *why = NULL;
  seal verdict = sealed(S("abc"), (str){supplied, n}, trace, &why);
  if (n < 64) __CPROVER_assert(verdict == SEAL_UNRESOLVED && why, "partial receipt cannot pass");
  else {
    const sha256_hex expected = sha256(trace);
    _Bool equal = !memcmp(supplied, expected.hex, 64);
    __CPROVER_assert(verdict == (equal ? SEAL_MATCHES : SEAL_DIFFERS), "receipt must identify this trace");
    __CPROVER_assert((why == NULL) == equal, "explain disagreement");
  }
}
