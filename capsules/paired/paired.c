#define _GNU_SOURCE
#include "../file/capsule.h"
#include "../sha256/capsule.h"
#include "../whole/capsule.h"
#include <stdio.h>
typedef struct { sha256_hex digest; long long us, kib; } sample;
#ifdef _WIN32
#include "platform.h"
#else
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>



static long now(void) {
  struct timespec t;
  if (clock_gettime(CLOCK_MONOTONIC, &t)) die("no monotonic clock");
  return t.tv_sec * 1000000L + t.tv_nsec / 1000;
}

static sample measure(const char *driver, const char *side, const char *script, const char *out) {
  if (access(out, F_OK) == 0) die("old trace %s", out);
  const long start = now();
  pid_t child = fork();
  if (child < 0) die("cannot start driver");
  if (!child) {
    execl(driver, driver, side, script, out, (char *)NULL);
    _exit(127);
  }
  int status;
  struct rusage usage;
  if (wait4(child, &status, 0, &usage) != child || status) die("driver failed for %s", out);
#ifdef __APPLE__
#define RSS_KIB(bytes) ((bytes) / 1024)
#else
#define RSS_KIB(value) (value)
#endif
  return (sample){.us = now() - start, .kib = RSS_KIB(usage.ru_maxrss)};
}
#endif

static const char *whole_client(str t, str *script) {
  if (!str_starts(t, S("client-trace ")) || t.n < 15 || t.p[13] < '1' || t.p[13] > '5' || t.p[14] != '\n')
    return "not a client-trace 1 to 5";
  return whole_body((str){t.p + 15, t.n - 15}, script);
}

static sha256_hex checked(const char *out, bool client, sha256_hex input) {
  file f = file_map(out);
  if (!f.ok) die("missing trace %s", out);
  str named;
  const char *error = client ? whole_client(f.text, &named) : whole(f.text, &named);
  if (error) die("%s in %s", error, out);
  if (memcmp(named.p, input.hex, 64)) die("wrong input for %s", out);
  const sha256_hex hash = sha256(f.text);
  file_unmap(f);
  return hash;
}

#ifdef _WIN32
#include "../base/platform.h"
#endif
int main(int argc, char **argv) {
#ifdef _WIN32
  binary_output();
#endif
  if (argc != 4) die("expected domain, driver and script");
  const bool client = !strcmp(argv[1], "client");
  if (!client && strcmp(argv[1], "server")) die("expected client or server");
  file script = file_map(argv[3]);
  if (!script.ok || !script.text.n) die("missing or empty script");
  const sha256_hex input = sha256(script.text);
  const char *order[] = {"original", "loader", "loader", "original"};
  const char *out[] = {"a1", "b1", "b2", "a2"};
  sample run[4];
  for (int i = 0; i < 4; i++) {
    run[i] = measure(argv[2], order[i], argv[3], out[i]);
    run[i].digest = checked(out[i], client, input);
  }
  for (int i = 0; i < 2; i++)
    if (strcmp(run[i].digest.hex, run[3 - i].digest.hex)) die("unstable %s trace", order[i]);
  const int differs = strcmp(run[0].digest.hex, run[1].digest.hex) != 0;
  printf("{\"script\":\"%s\",\"original\":\"%s\",\"loader\":\"%s\",\"abba_us\":[%lld,%lld,%lld,%lld],"
         "\"abba_kib\":[%lld,%lld,%lld,%lld],\"verdict\":\"%s\"}\n",
         input.hex, run[0].digest.hex, run[1].digest.hex, run[0].us, run[1].us, run[2].us, run[3].us,
         run[0].kib, run[1].kib, run[2].kib, run[3].kib, differs ? "fail" : "pass");
  if (fflush(stdout) || ferror(stdout)) die("cannot write comparison");
  return differs;
}
