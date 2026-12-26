/* capc-unwind: 18 */
/* Every log of up to 16 bytes, including embedded zeroes. Model libc reverse
 * search explicitly. No process, scheduler or game behavior is assumed. */
void *memrchr(const void *p, int c, size_t n) {
  const unsigned char *bytes = p;
  while (n) {
    n--;
    if (bytes[n] == (unsigned char)c) return (void *)(bytes + n);
  }
  return NULL;
}
extern size_t any(void);
int main(void) {
  char data[16];
  size_t n = any();
  __CPROVER_assume(n <= sizeof data);
  str line = last_line((str){data, n});
  __CPROVER_assert(line.p >= data && line.p + line.n <= data + n, "borrowed range");
  for (size_t i = 0; i < line.n; i++) __CPROVER_assert(line.p[i] != '\n', "single line");
  for (size_t i = (size_t)(line.p - data) + line.n; i < n; i++)
    __CPROVER_assert(data[i] == '\n', "only trailing newlines removed");
}
