#define _GNU_SOURCE
#include "capsule.h"
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

_Noreturn void die(const char *fmt, ...) {
  va_list v;
  va_start(v, fmt);
  fputs("wl: ", stderr), vfprintf(stderr, fmt, v), fputc('\n', stderr);
  va_end(v);
  exit(2);
}

arena arena_new(size_t reserve) {
  void *m = mmap(NULL, reserve, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  if (m == MAP_FAILED) die("cannot reserve %zu bytes", reserve);
  return (arena){m, 0, reserve};
}

void arena_free(arena *a) { munmap(a->base, a->size), *a = (arena){0}; }

void *arena_take(arena *a, size_t n) {
  size_t at = (a->used + 15) & ~(size_t)15;
  if (at > a->size || n > a->size - at) die("out of arena: %zu of %zu bytes used, %zu more asked", a->used, a->size, n);
  a->used = at + n;
  return a->base + at;
}

str arena_str(arena *a, const char *fmt, ...) {
  va_list v, again;
  va_start(v, fmt), va_copy(again, v);
  int n = vsnprintf(NULL, 0, fmt, v);
  va_end(v);
  if (n < 0) die("text cannot be formatted");
  char *p = arena_take(a, (size_t)n + 1);
  vsnprintf(p, (size_t)n + 1, fmt, again);
  va_end(again);
  return (str){p, (size_t)n};
}

file file_map(const char *path) {
  struct stat st;
  file f = {{"", 0}, false};
  int fd = open(path, O_RDONLY | O_CLOEXEC);
  if (fd < 0) return f;
  if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size <= INT_MAX) {
    f.ok = true;
    if (st.st_size > 0) {
      void *m = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE | MAP_POPULATE, fd, 0);
      if (m == MAP_FAILED) f.ok = false;
      else f.text = (str){m, (size_t)st.st_size};
    }
  }
  close(fd);
  return f;
}

void file_unmap(file f) { if (f.text.n) munmap((void *)f.text.p, f.text.n); }
