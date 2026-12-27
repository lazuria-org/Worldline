/* Native library checks and a deterministic, game-free child for ask and paired. */
#include "diff/capsule.h"
#include "file/capsule.h"
#include "sealed/capsule.h"
#include "sha256/capsule.h"
#include "whole/capsule.h"
#include <stdio.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#define OS "windows"
#elif defined(__APPLE__)
#define OS "macos"
#elif defined(__linux__)
#define OS "linux"
#endif
#if defined(__x86_64__)
#define CPU "x64"
#elif defined(__aarch64__)
#define CPU "arm64"
#endif

#define SCRIPT "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
#define TRACE "lockstep-trace 1\nscript " SCRIPT "\nend 3\n"
#define PIN "f7f299d750ff4356f01c9f712ec5c9cb0094a376205e8cb61519d722c3d9f994"

static int check(void) {
  arena a = arena_new(1 << 20);
  char *p = arena_take(&a, 11);
  memcpy(p, "abc", 3);
  if ((uintptr_t)p % 16 || (uintptr_t)arena_take(&a, 9001) % 16 ||
      !str_eq(arena_str(&a, "%s %d", "case", 32), S("case 32")) || memcmp(p, "abc", 3)) return 3;
  file input = file_map("script"), empty = file_map("empty");
  if (!input.ok || !str_eq(input.text, S("abc")) || !empty.ok || empty.text.n ||
      file_map(".").ok || file_map("missing").ok || strcmp(sha256(input.text).hex, SCRIPT)) return 4;
  file_unmap(input);
  file_unmap(empty);
  str script;
  const char *why = NULL;
  if (whole(S(TRACE), &script) || !str_eq(script, S(SCRIPT)) || !whole(S("broken"), &script) ||
      sealed(S("abc"), S(PIN), S(TRACE), &why) != SEAL_MATCHES ||
      sealed(S("xyz"), S(PIN), S(TRACE), &why) == SEAL_MATCHES) return 5;
  bool match = false;
  str report = diff(&a, S("left"), S(TRACE), S("right"), S(TRACE), &match);
  if (!match || !report.n) return 6;
  fwrite(report.p, 1, report.n, stdout);
  report = diff(&a, S("left"), S("a\nb\n"), S("right"), S("a\nc\n"), &match);
  if (match || !report.n) return 7;
  fwrite(report.p, 1, report.n, stdout);
  return ferror(stdout);
}

int main(int argc, char **argv) {
#ifdef _WIN32
  if (_setmode(_fileno(stdout), _O_BINARY) < 0) return 2;
#endif
  if (argc == 1) return puts("portable-driver-v1") < 0;
  if (argc == 2 && !strcmp(argv[1], "platform")) return puts(OS "-" CPU) < 0;
  if (argc == 2 && !strcmp(argv[1], "self")) return check();
  if (argc == 2 && !strcmp(argv[1], "script")) return fputs(TRACE, stdout) < 0;
  if (argc != 4 || strcmp(argv[2], "script") ||
      (strcmp(argv[1], "original") && strcmp(argv[1], "loader"))) return 2;
  FILE *out = fopen(argv[3], "wb");
  return !out || fputs(TRACE, out) < 0 || fclose(out);
}
