#define _GNU_SOURCE
#include "capsule.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include "platform.h"
#else
#include <sys/mman.h>
#endif

/* Under AddressSanitizer an arena is out of bounds except for what was taken from it, with a gap between pieces. */
#ifdef __has_feature
#if __has_feature(address_sanitizer)
#include <sanitizer/asan_interface.h>
#define GAP 16
#endif
#endif
#ifndef GAP
#define GAP 0
#define ASAN_POISON_MEMORY_REGION(p, n) ((void)(p), (void)(n))
#define ASAN_UNPOISON_MEMORY_REGION(p, n) ((void)(p), (void)(n))
#endif

static void *lend(arena *a, size_t at, size_t n) {
  if (at > a->size || n > a->size - at) die("out of arena: %zu of %zu bytes used, %zu more asked", a->used, a->size, n);
#ifdef _WIN32
  commit_pages(a, at, n);
#endif
  const size_t left = a->size - at - n;
  a->used = at + n;
  ASAN_UNPOISON_MEMORY_REGION(a->base + at, n);
  ASAN_POISON_MEMORY_REGION(a->base + at + n, left < 4096 ? left : 4096); /* enough to see a near miss */
  return a->base + at;
}

_Noreturn void die(const char *fmt, ...) {
  va_list v;
  va_start(v, fmt);
  fputs("wl: ", stderr), vfprintf(stderr, fmt, v), fputc('\n', stderr);
  va_end(v);
  exit(2);
}

arena arena_new(size_t reserve) {
#ifdef _WIN32
  void *m = reserve_pages(reserve);
#else
  void *m = mmap(NULL, reserve, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  if (m == MAP_FAILED) die("cannot reserve %zu bytes", reserve);
#endif
  return (arena){m, 0, reserve};
}

void *arena_take(arena *a, size_t n) {
  return lend(a, (a->used + (a->used > 0) * GAP + 15) & ~(size_t)15, n);
}

char *arena_more(arena *a, size_t n) { return lend(a, a->used, n); }

str arena_str(arena *a, const char *fmt, ...) {
  va_list v, again;
  va_start(v, fmt), va_copy(again, v);
  int n = vsnprintf(NULL, 0, fmt, v);
  va_end(v);
  char *p = arena_take(a, (size_t)n); /* a format that fails gives -1, and no arena has room for that */
  arena_more(a, 1);
  vsnprintf(p, (size_t)n + 1, fmt, again);
  va_end(again);
  return (str){p, (size_t)n};
}
