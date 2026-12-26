/* Model one POSIX open, stat and mapping of up to 4096 bytes. No file
 * contents, page faults, concurrent truncation or kernel behavior are proved. */
extern _Bool choice(void);
extern size_t any(void);
static char page[4096];
static size_t size;
static _Bool opened, inspected, regular, mapped, requested;
int open(const char *name, int flags, ...) { return opened ? 3 : -1; }
int fstat(int fd, struct stat *st) {
  if (fd < 0 || !inspected) return -1;
  st->st_mode = regular ? S_IFREG : S_IFDIR;
  st->st_size = (off_t)size;
  return 0;
}
void *mmap(void *p, size_t n, int prot, int flags, int fd, off_t offset) {
  __CPROVER_assert(fd == 3 && n == size && size && regular && inspected, "map only a regular file");
  __CPROVER_assert(prot == PROT_READ && offset == 0, "read-only and from start");
  requested = 1;
  return mapped ? page : MAP_FAILED;
}
int close(int fd) { return fd >= 0 ? 0 : -1; }
int main(void) {
  size = any();
  __CPROVER_assume(size <= sizeof page);
  opened = choice();
  inspected = choice();
  regular = choice();
  mapped = choice();
  file f = file_map("file");
  __CPROVER_assert(requested == (opened && inspected && regular && size), "exactly when needed");
  __CPROVER_assert(f.ok == (opened && inspected && regular && (!size || mapped)), "result status");
  if (f.ok) __CPROVER_assert(f.text.n == size && (!size || f.text.p == page), "exact read range");
}
