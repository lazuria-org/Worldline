/* Judge of `sha256`. The reference uses the JDK provider. TinyCC builds the portable path and Clang the one with CPU
 * instructions, so the same answers judge both. */
#include "capsule.h"
#include <capsule_c/judge.h>
#include <stdio.h>

typedef sha256_hex (*sha_fn)(str);

static size_t answer(cap_fn subject, const char *s, size_t n, char *out, size_t room) {
  sha256_hex value = ((sha_fn)subject)((str){s, n});
  const size_t digits = sizeof value.hex - 1;
  if (room < digits || value.hex[digits] != 0) return 0;
  memcpy(out, value.hex, digits);
  return digits;
}

static const char bytes[1 << 20];

/* Hashes.java, JDK 21 SUN provider. Check the entire returned string,
 * including its terminator, on both the short inputs and the timed workload. */
static cap_verdict known_answers(cap_fn subject, char *why, size_t size) {
  static const struct { const char *p; size_t n; char expected[65]; } cases[] = {
    {"", 0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
    {"abc", 3, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
    {bytes, sizeof bytes, "30e14955ebf1352266dc2ff8067e68104607e750abb9d3b36582b8af909fcb58"},
  };
  for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
    sha256_hex value = ((sha_fn)subject)((str){cases[i].p, cases[i].n});
    if (memcmp(value.hex, cases[i].expected, sizeof value.hex)) {
      snprintf(why, size, "JDK answer differs for %zu bytes", cases[i].n);
      return CAP_FAIL;
    }
  }
  snprintf(why, size, "empty input, abc and the 1 MiB workload");
  return CAP_PASS;
}

static const cap_check VECTORS[] = {{"format/jdk", "Compared", known_answers}};

static void work(cap_fn subject) {
  ((sha_fn)subject)((str){bytes, sizeof bytes});
}

#define EIGHT "01234567"
static const char *const START[] = {"abc", EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT, EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT EIGHT "\n", NULL};
static const cap_judge JUDGE = {.symbol = "sha256", .checks = VECTORS, .count = 1, .work = work, .units = 1, .answer = answer, .start = START};
const cap_judge *capsule_judge(void) { return &JUDGE; }
