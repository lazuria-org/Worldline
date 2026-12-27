#ifdef WL_ASK_JOBS
static HANDLE finish_any(job *jobs, int count, int *status) {
  HANDLE active[MAXIMUM_WAIT_OBJECTS];
  DWORD n = 0;
  for (int i = 0; i < count; i++)
    if (jobs[i].in.pid) {
      if (n >= MAXIMUM_WAIT_OBJECTS)
        die("too many workers");
      active[n++] = jobs[i].in.pid;
    }
  DWORD i = WaitForMultipleObjects(n, active, FALSE, INFINITE);
  if (i >= n)
    die("waiting for driver failed");
  *status = completed(active[i]);
  return active[i];
}
#else
/* Process, capture and directory-lock adapters. The evidence format is shared. */
#ifdef _WIN32
#include "../file/platform.h"
typedef struct {
  HANDLE pid, said, log;
} game;
typedef HANDLE process_id;
static HANDLE capture_file(void) {
  char base[MAX_PATH], name[MAX_PATH];
  DWORD len = GetTempPathA(sizeof base, base);
  if (!len || len >= sizeof base || !GetTempFileNameA(base, "wla", 0, name))
    die("temporary file name");
  HANDLE h = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,
                         TRUNCATE_EXISTING, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
  if (h == INVALID_HANDLE_VALUE) {
    DeleteFileA(name);
    die("temporary file");
  }
  return h;
}
static game start(const char *original, const char *situation) {
  game g = {NULL, capture_file(), capture_file()};
  const char *args[] = {original, situation, NULL};
  g.pid = launch_driver(original, args, g.said, g.log);
  if (!g.pid)
    die("cannot run %s", original);
  return g;
}
static file read_back(HANDLE h) {
  file f = view_of(h);
  CloseHandle(h);
  if (!f.ok)
    die("cannot read capture");
  return f;
}
static int available(void) {
  DWORD_PTR mask, system;
  if (!GetProcessAffinityMask(GetCurrentProcess(), &mask, &system))
    die("processor affinity");
  int count = __builtin_popcountll((unsigned long long)mask);
  return count > MAXIMUM_WAIT_OBJECTS ? MAXIMUM_WAIT_OBJECTS : count;
}
static bool locked(const char *dir) {
  if (GetFileAttributesA(dir) == INVALID_FILE_ATTRIBUTES ||
      !(GetFileAttributesA(dir) & FILE_ATTRIBUTE_DIRECTORY))
    return false;
  /* An exclusive handle on the directory itself also blocks publication by rename. */
  char lock[MAX_PATH];
  int n = snprintf(lock, sizeof lock, "%s/.ask.lock", dir);
  if (n < 0 || (size_t)n >= sizeof lock)
    return false;
  return CreateFileA(lock, GENERIC_WRITE | DELETE, 0, NULL, OPEN_ALWAYS,
                     FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL) != INVALID_HANDLE_VALUE;
}
static int completed(HANDLE child) {
  DWORD code;
  if (WaitForSingleObject(child, INFINITE) != WAIT_OBJECT_0 || !GetExitCodeProcess(child, &code))
    die("could not wait");
  CloseHandle(child);
  return code != 0;
}
static bool publish_answer(const char *part, const char *place) {
  return MoveFileExA(part, place, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}
#else
typedef pid_t process_id;
static int capture_fd(void) {
  FILE *f = tmpfile();
  if (!f)
    die("cannot create capture");
  int fd = dup(fileno(f));
  if (fd < 0 || fcntl(fd, F_SETFD, FD_CLOEXEC) < 0 || fclose(f))
    die("cannot open capture");
  return fd;
}
static file read_back(int fd) {
  struct stat info;
  if (fstat(fd, &info) || info.st_size < 0)
    die("cannot read capture");
  size_t n = (size_t)info.st_size;
  const char *view = n ? mmap(NULL, n, PROT_READ, MAP_PRIVATE, fd, 0) : "";
  if (view == MAP_FAILED || close(fd))
    die("cannot map capture");
  return (file){{view, n}, true};
}
#endif
#if defined(_WIN32) || defined(__APPLE__)
static const char *last_lf(const char *s, size_t n) {
  while (n)
    if (s[--n] == '\n')
      return s + n;
  return NULL;
}
#endif
#endif
