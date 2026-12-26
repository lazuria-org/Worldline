/* capc-unwind: 68 */
/* Known-answer interoperability test, portable path only. The byte string
 * "abc" must yield the standard 64 lowercase digits and their terminator.
 * This checks only this concrete input and its memory accesses. */
int main(void) {
  sha256_hex got = sha256(S("abc"));
  __CPROVER_assert(!memcmp(got.hex,
      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", 65),
      "known-answer vector including terminator");
}
