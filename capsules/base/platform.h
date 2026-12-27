/* Only the Windows back end needs explicit commit. Each loan is private
 * to the caller. Recommitting a shared page preserves already written bytes. */
#pragma once
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <io.h>
#include <fcntl.h>
static inline void binary_output(void) {
  if (_setmode(_fileno(stdout), _O_BINARY) < 0)
    die("cannot set stdout to binary");
}
static inline void *reserve_pages(size_t n) {
  void *p = VirtualAlloc(NULL, n, MEM_RESERVE, PAGE_READWRITE);
  if (!p)
    die("cannot reserve %zu bytes", n);
  return p;
}
static inline void commit_pages(arena *a, size_t offset, size_t n) {
  if (n && !VirtualAlloc(a->base + offset, n, MEM_COMMIT, PAGE_READWRITE))
    die("cannot commit arena pages");
}
#endif

#ifdef _WIN32
/* Only file paths and fixed ASCII switches are accepted. Keep the executable
 * separate from the command line and run it directly, including paths with spaces. */
static inline HANDLE launch_driver(const char *exe, const char *const args[], HANDLE out, HANDLE err) {
  static HANDLE family;
  if (!family) {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {0};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    family = CreateJobObjectA(NULL, NULL);
    if (!family ||
        !SetInformationJobObject(family, JobObjectExtendedLimitInformation, &limits, sizeof limits))
      die("cannot configure child lifetime");
  }
  char command[32768];
  size_t used = 0;
  for (int i = 0; args[i]; i++) {
    size_t n = strlen(args[i]);
    if (!n || n + 4 > sizeof command - used || args[i][n - 1] == '\\' || strchr(args[i], '"'))
      die("invalid driver argument");
    if (i)
      command[used++] = ' ';
    command[used++] = '"';
    memcpy(command + used, args[i], n);
    used += n;
    command[used++] = '"';
  }
  command[used] = 0;
  STARTUPINFOA startup = {0};
  PROCESS_INFORMATION child;
  startup.cb = sizeof startup;
  if (out) {
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = out;
    startup.hStdError = err;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    if (!SetHandleInformation(out, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT) ||
        !SetHandleInformation(err, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT))
      die("output handles");
  }
  BOOL ok = CreateProcessA(exe, command, NULL, NULL, out != NULL, CREATE_SUSPENDED | CREATE_NO_WINDOW, NULL,
                           NULL, &startup, &child);
  if (out && (!SetHandleInformation(out, HANDLE_FLAG_INHERIT, 0) ||
              !SetHandleInformation(err, HANDLE_FLAG_INHERIT, 0)))
    die("reset output handles");
  if (!ok)
    return NULL;
  if (!AssignProcessToJobObject(family, child.hProcess) || ResumeThread(child.hThread) == (DWORD)-1) {
    TerminateProcess(child.hProcess, 2);
    die("driver could not start");
  }
  CloseHandle(child.hThread);
  return child.hProcess;
}
#endif
