#include "../base/platform.h"
#include <psapi.h>
static sample measure(const char *driver, const char *side, const char *script, const char *out) {
  if (GetFileAttributesA(out) != INVALID_FILE_ATTRIBUTES)
    die("old trace %s", out);
  LARGE_INTEGER start, end, freq;
  if (!QueryPerformanceFrequency(&freq) || !QueryPerformanceCounter(&start))
    die("no monotonic clock");
  const char *args[] = {driver, side, script, out, NULL};
  HANDLE child = launch_driver(driver, args, NULL, NULL);
  PROCESS_MEMORY_COUNTERS usage;
  DWORD code;
  if (!child || WaitForSingleObject(child, INFINITE) != WAIT_OBJECT_0 || !GetExitCodeProcess(child, &code) ||
      code || !QueryPerformanceCounter(&end) || !GetProcessMemoryInfo(child, &usage, sizeof usage))
    die("driver failed for %s", out);
  CloseHandle(child);
  return (sample){.us = (end.QuadPart - start.QuadPart) * 1000000 / freq.QuadPart,
                  .kib = (long long)(usage.PeakWorkingSetSize / 1024)};
}
