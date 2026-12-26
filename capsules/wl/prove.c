/* capc-unwind: 22 */
/* All non-NUL names up to 16 bytes. File selection must be an exact suffix
 * match before verify tries to remove the extension from the directory entry. */
extern size_t any(void);
int main(void) {
  struct dirent entry;
  size_t n = any();
  __CPROVER_assume(n <= 16);
  entry.d_name[n] = 0;
  for (size_t i = 0; i < n; i++) __CPROVER_assume(entry.d_name[i] != 0);
  int expected = n >= 7 && !memcmp(entry.d_name + n - 7, ".script", 7);
  __CPROVER_assert(is_script(&entry) == expected, "only exact script suffixes");
}
