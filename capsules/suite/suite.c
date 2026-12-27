#include "../file/capsule.h"
#include "../sha256/capsule.h"
#include "../whole/capsule.h"
#include <stdio.h>

typedef struct { str id, value; } row;

static str line(str *text) {
  const char *p = memchr(text->p, '\n', text->n);
  if (!p) die("missing or incomplete row");
  const size_t n = (size_t)(p - text->p);
  str result = {text->p, n};
  *text = (str){p + 1, text->n - n - 1};
  return result;
}

static bool identifier(str id) {
  if (!id.n || id.n > 64) return false;
  for (size_t i = 0; i < id.n; i++) {
    char c = id.p[i];
    if ((c < 'a' || c > 'z') && (c < '0' || c > '9') && c != '-') return false;
  }
  return true;
}

static bool after(str a, str b) {
  for (size_t i = 0; i < b.n; i++) {
    if (i == a.n) return false;
    if (a.p[i] != b.p[i]) return a.p[i] > b.p[i];
  }
  return a.n > b.n;
}

static row read_row(str *text) {
  str s = line(text);
  const char *tab = memchr(s.p, '\t', s.n);
  if (!tab || s.n > 4096) die("expected a bounded tab-separated row");
  str id = {s.p, (size_t)(tab - s.p)}, value = {tab + 1, s.n - id.n - 1};
  if (!identifier(id) || !value.n) die("invalid identifier or empty value");
  for (size_t i = 0; i < value.n; i++)
    if (value.p[i] < ' ' || value.p[i] > '~') die("expected printable ASCII");
  return (row){id, value};
}

static str observations(str trace, sha256_hex digest) {
  if (!str_eq(line(&trace), S("worldline-trace 1"))) die("unknown observation protocol");
  str input;
  const char *error = whole_body(trace, &input);
  if (error) die("%s", error);
  if (memcmp(input.p, digest.hex, 64)) die("observations for another input");
  line(&trace);
  return trace;
}

static int compare(str script, str expected, str a, str b) {
  const sha256_hex digest = sha256(script);
  const str prefix = S("worldline-v1\tb1.7.3\t"), header = line(&script);
  if (!str_starts(header, prefix)) die("unsupported contract");
  str projection = {header.p + prefix.n, header.n - prefix.n};
  if (!identifier(projection) || !script.n) die("missing projection or cases");
  str pin = line(&expected);
  if (pin.n != 71 || !str_starts(pin, S("script ")) || memcmp(pin.p + 7, digest.hex, 64))
    die("expected answers for another input");
  str actual = observations(a, digest);
  if (!str_eq(a, b)) die("unstable observations");
  str previous = S(""), first = S("");
  size_t count = 0;
  while (script.n) {
    row test = read_row(&script), want = read_row(&expected), got = read_row(&actual);
    if (!after(test.id, previous)) die("duplicate or unordered case");
    if (!str_eq(test.id, want.id) || !str_eq(test.id, got.id)) die("case identity mismatch");
    if (!first.n && !str_eq(want.value, got.value)) first = test.id;
    previous = test.id;
    count++;
  }
  if (expected.n || !str_starts(actual, S("end "))) die("unexpected rows");
  line(&actual);
  if (actual.n) die("trailing observations");
  printf("projection=%.*s cases=%zu input=%s verdict=%s%.*s\n",
         STR_ARG(projection), count, digest.hex, first.n ? "fail first=" : "pass", STR_ARG(first));
  return first.n ? 1 : 0;
}

#ifdef _WIN32
#include "../base/platform.h"
#endif
int main(int argc, char **argv) {
#ifdef _WIN32
  binary_output();
#endif
  if (argc != 5) die("expected moments, reference and two observations");
  file inputs[4];
  for (int i = 0; i < 4; i++) {
    inputs[i] = file_map(argv[i+1]);
    if (!inputs[i].ok) die("missing input %s", argv[i+1]);
  }
  int result = compare(inputs[0].text, inputs[1].text, inputs[2].text, inputs[3].text);
  /* The four mappings last exactly as long as this single-shot CLI. */
  return fflush(stdout) || ferror(stdout) ? 2 : result;
}
