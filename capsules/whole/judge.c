/* Judge of `whole`. Locked. */
#include "capsule.h"
#include <capsule_c/judge.h>
#include <stdio.h>

typedef const char *(*whole_fn)(str, str *);
#define HASH "5849ca85b468b81894396c57cc6d514a83c63fd7cac7b7cb50f18b81e2eef0d1"
#define TOP "lockstep-trace 1\nscript " HASH "\n"
static const struct { const char *text, *said; } CASE[] = {
    {TOP "end 3\n", NULL}, {TOP "t 1 a=b\nend 4\n", NULL}, {"lockstep-trace 4\nscript " HASH "\nx\n\nend 5\n", NULL},
    {TOP "a\nb\nc\nd\ne\nf\nend 9\n", NULL}, {TOP "a\nb\nc\nd\ne\nf\ng\nend 10\n", NULL},
    {"", "not a lockstep-trace 1 to 4"}, {"lockstep-trace 1", "not a lockstep-trace 1 to 4"}, {"lockstep-trace 1\n", "it does not name its script"}, {"lockstep-trace 0\nscript " HASH "\nend 3\n", "not a lockstep-trace 1 to 4"},
    {"lockstep-trace 5\nscript " HASH "\nend 3\n", "not a lockstep-trace 1 to 4"}, {"lockstep-trace 12\nscript " HASH "\nend 3\n", "not a lockstep-trace 1 to 4"}, {"client-trace 1\nscript " HASH "\nend 3\n", "not a lockstep-trace 1 to 4"},
    {"lockstep-trace 1\nend 2\n", "it does not name its script"}, {"lockstep-trace 1\nscript 5849\nend 3\n", "it does not name its script"}, {"lockstep-trace 1\nscript " HASH, "it does not name its script"},
    {"lockstep-trace 1\nscript " HASH "0\nend 3\n", "it does not name its script"}, {"lockstep-trace 1\nscripts" HASH "\nend 3\n", "it does not name its script"},
    {"lockstep-trace 1\nscript 0000000000000000000000000000000000000000000000000000000000\nend 3\n",
     "no `end` line: the run was cut short"},
    {TOP "zzz 3\n", "no `end` line: the run was cut short"},
    {TOP "end 3", "the last line has no end"}, {TOP "t 1 a=b\nend 4", "the last line has no end"}, {TOP, "no `end` line: the run was cut short"}, {TOP "t 1 a=b\n", "no `end` line: the run was cut short"}, {TOP "end \n", "no `end` line: the run was cut short"}, {TOP "end\n", "no `end` line: the run was cut short"},
    {TOP "end 3x\n", "no `end` line: the run was cut short"}, {TOP "end /3\n", "no `end` line: the run was cut short"}, {TOP "end 3:\n", "no `end` line: the run was cut short"}, {TOP "end -3\n", "no `end` line: the run was cut short"}, {TOP "end 3\n\n", "no `end` line: the run was cut short"},
    {TOP "end 18446744073709551619\n", "no `end` line: the run was cut short"}, {TOP "end 1000000000000000003\n", "no `end` line: the run was cut short"}, {TOP "end 100000000000000003\n", "the `end` line counts other lines"},
    {TOP "end 2\n", "the `end` line counts other lines"}, {TOP "end 4\n", "the `end` line counts other lines"}, {TOP "x\nend 3\n", "the `end` line counts other lines"}};
static char *fence;

static cap_verdict table(cap_fn subject, char *why, size_t size) {
  const int n = sizeof CASE / sizeof *CASE;
  for (int i = 0; i < n; i++) {
    const size_t len = strlen(CASE[i].text);
    str script = {"", 0};
    char *p = fence - len;
    memcpy(p, CASE[i].text, len);
    const char *said = ((whole_fn)subject)((str){p, len}, &script);
    if (!said != !CASE[i].said || (said && strcmp(said, CASE[i].said)))
      return snprintf(why, size, "case %d: said `%s`, expected `%s`", i, said ? said : "whole", CASE[i].said ? CASE[i].said : "whole"), CAP_FAIL;
    if (!said && (script.n != 64 || memcmp(script.p, HASH, 64))) return snprintf(why, size, "case %d: wrong script hash", i), CAP_FAIL;
  }
  return snprintf(why, size, "%d traces, whole and broken", n), CAP_PASS;
}

static void work(cap_fn subject) {
  enum { N = 1 << 20 };
  static char t[N];
  str script;
  if (!*t) {
    memset(t, 'x', N), memcpy(t, TOP, sizeof TOP - 1);
    for (int i = 199; i < N; i += 100) t[i] = '\n';
    memcpy(t + N - 7, "\nend 9\n", 7);
  }
  ((whole_fn)subject)((str){t, N}, &script);
}

static const cap_check CHECKS[] = {{"equivalence/table", "Compared", table}};
static const cap_judge JUDGE = {.symbol = "whole", .checks = CHECKS, .count = 1, .work = work, .units = 1};
const cap_judge *capsule_judge(void) {
  fence = cap_fence(2 * 4096);
  return &JUDGE;
}
