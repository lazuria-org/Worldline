#define _GNU_SOURCE
#include "capsule.h"
#ifdef _WIN32
#include "platform.h"
file file_map(const char *path) { return map_windows(path); }
void file_unmap(file f) { unmap_windows(f); }
#else
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef MAP_POPULATE
#define MAP_POPULATE 0
#endif

file file_map(const char *path) {
  struct stat st;
  const int fd = open(path, O_RDONLY | O_CLOEXEC);
  file f = {{"", 0}, !fstat(fd, &st) && S_ISREG(st.st_mode)};
  if (f.ok && st.st_size) { /* an empty file cannot be mapped */
    void *m = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE | MAP_POPULATE, fd, 0);
    f = (file){{m, (size_t)st.st_size}, m != MAP_FAILED};
  }
  close(fd);
  return f;
}

void file_unmap(file f) { munmap((void *)f.text.p, f.text.n); }
#endif
