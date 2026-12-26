/* Judge of `sealed`. */
#include "capsule.h"
#include <capsule_c/judge.h>
#include <stdio.h>

typedef seal (*sealed_fn)(str, str, str, const char **);
#define SCRIPT "ticks 1\n" /* its hash, by sha256sum, is in every trace here */
#define TOP "lockstep-trace 1\nscript 58cc99c1a939a3e8f573d211f2f555459ad89bf4610ccdf079b50a30a28a75d6\n"
#define TRACE TOP "end 3\n"
#define FROZEN "705dbe81ba1f01a2ddad566a34924ff00dde35da7e9e27fb6c804531947c02b8"
static const struct { const char *name; str script, frozen, trace; seal said; const char *why; } CASE[] = {
    {"the frozen one", S(SCRIPT), S(FROZEN), S(TRACE), SEAL_MATCHES, NULL},
    {"a line end after the hash", S(SCRIPT), S(FROZEN "\n"), S(TRACE), SEAL_MATCHES, NULL},
    {"no hash", S(SCRIPT), S(""), S(TRACE), SEAL_UNRESOLVED, "the frozen hash is not whole"},
    {"half a hash", S(SCRIPT), {FROZEN, 63}, S(TRACE), SEAL_UNRESOLVED, "the frozen hash is not whole"},
    {"another script", S("ticks 2\n"), S(FROZEN), S(TRACE), SEAL_DIFFERS, "the trace comes from another script"},
    {"another trace", S(SCRIPT), S(FROZEN), S(TOP "t 1\nend 4\n"), SEAL_DIFFERS, "the trace is not the frozen one"},
    {"a trace cut short", S(SCRIPT), S(FROZEN), S(TOP), SEAL_DIFFERS, "no `end` line: the run was cut short"}};

static cap_verdict table(cap_fn subject, char *why, size_t size) {
  for (size_t i = 0; i < sizeof CASE / sizeof *CASE; i++) {
    const char *said = "nothing";
    const seal got = ((sealed_fn)subject)(CASE[i].script, CASE[i].frozen, CASE[i].trace, &said);
    if (got != CASE[i].said || !said != !CASE[i].why || (said && strcmp(said, CASE[i].why))) return snprintf(why, size, "%s: %d, `%s`", CASE[i].name, (int)got, said ? said : "matches"), CAP_FAIL;
  }
  return snprintf(why, size, "%zu cases, each with its own reason", sizeof CASE / sizeof *CASE), CAP_PASS;
}

/* Full receipt verification, including early exits for incomplete evidence. */
static void work(cap_fn subject) {
  const char *why = NULL;
  for (size_t i = 0; i < sizeof CASE / sizeof *CASE; i++) {
    const seal actual = ((sealed_fn)subject)(CASE[i].script, CASE[i].frozen, CASE[i].trace, &why);
    if (actual != CASE[i].said) __builtin_trap();
  }
}

static const cap_check CHECKS[] = {{"equivalence/table", "Compared", table}};
static const cap_judge JUDGE = {.symbol = "sealed", .checks = CHECKS, .count = 1, .work = work, .units = 1};
const cap_judge *capsule_judge(void) { return &JUDGE; }
