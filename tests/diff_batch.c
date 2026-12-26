/* The same as DiffOracle.java, with diff: diff_batch DIR COUNT OUT. Inputs sit against a page that faults. */
#define _GNU_SOURCE
#include "../capsules/diff/capsule.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>

static str guarded(file f) { /* one byte read past the end ends the test */
  const size_t page = 4096, whole = (f.text.n + page - 1) / page * page;
  char *m = mmap(NULL, whole + page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (m == MAP_FAILED || mprotect(m + whole, page, PROT_NONE)) abort();
  char *p = m + whole - f.text.n;
  if (f.text.n) memcpy(p, f.text.p, f.text.n);
  return (str){p, f.text.n};
}

int main(int argc, char **argv) {
  if (argc != 4) return 2;
  FILE *out = fopen(argv[3], "w");
  if (!out) return 2;
  for (int i = 0; i < atoi(argv[2]); i++) {
    char path[512];
    bool same;
    snprintf(path, sizeof path, "%s/%d.a", argv[1], i);
    const file x = file_map(path);
    snprintf(path, sizeof path, "%s/%d.b", argv[1], i);
    const file y = file_map(path);
    if (!x.ok || !y.ok) return 2;
    arena a = arena_new(1 << 26);
    const str r = diff(&a, S("left"), guarded(x), S("right"), guarded(y), &same);
    fprintf(out, "# %d\n%.*s", i, STR_ARG(r));
    arena_free(&a), file_unmap(x), file_unmap(y);
  }
  return fclose(out) ? 2 : 0;
}
