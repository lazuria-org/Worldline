#include "capsule.h"

enum { MAX_DETAILS = 25 };
typedef struct { str kind, unit, field, expected, actual; } field_diff;
typedef struct { str *v; int n; } tokens;

/* -- Splitting, with the exact edge cases of Java's split("\\s+") --------------------------------- */

static bool space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

static tokens split(arena *a, str s) { /* a leading space gives an empty first token, a trailing one nothing */
  tokens t = {0};
  size_t most = 1;
  for (size_t i = 0; i < s.n; i++) most += space(s.p[i]);
  t.v = arena_take(a, most * sizeof *t.v);
  for (size_t i = 0; i <= s.n;) {
    size_t from = i;
    while (i < s.n && !space(s.p[i])) i++;
    t.v[t.n++] = (str){s.p + from, i - from};
    if (i == s.n) break;
    while (i < s.n && space(s.p[i])) i++;
  }
  while (t.n && t.v[t.n - 1].n == 0) t.n--;
  return t;
}

static bool split_once(str s, str *head, str *rest) { /* split("\\s+", 2); false when there is no rest */
  size_t i = 0, k;
  while (i < s.n && !space(s.p[i])) i++;
  *head = (str){s.p, i};
  if (i == s.n) return false;
  for (k = i; k < s.n && space(s.p[k]); k++) {}
  *rest = (str){s.p + k, s.n - k};
  return true;
}

static str join(arena *a, tokens t) {
  size_t n = 0;
  for (int i = 0; i < t.n; i++) n += t.v[i].n + 1;
  char *p = arena_take(a, n), *w = p;
  for (int i = 0; i < t.n; i++) {
    if (i) *w++ = ' ';
    memcpy(w, t.v[i].p, t.v[i].n), w += t.v[i].n;
  }
  return (str){p, (size_t)(w - p)};
}

static bool integer(str s) {
  size_t i = s.n && s.p[0] == '-';
  if (i == s.n) return false;
  for (; i < s.n; i++) if (s.p[i] < '0' || s.p[i] > '9') return false;
  return true;
}

/* -- One line against another ----------------------------------------------------------------------- */

static bool pair(str t, str *key, str *value) {
  const char *eq = memchr(t.p, '=', t.n);
  if (!eq || eq == t.p) return false;
  *key = (str){t.p, (size_t)(eq - t.p)};
  *value = (str){eq + 1, t.n - key->n - 1};
  return true;
}

static bool lookup(tokens t, int from, int to, str key, str *value) { /* the last one wins, as in a map */
  str k, v;
  bool found = false;
  for (int i = from; i < to; i++) if (pair(t.v[i], &k, &v) && str_eq(k, key)) *value = v, found = true;
  return found;
}

static str dotted(arena *a, str prefix, str name) { return arena_str(a, "%.*s.%.*s", STR_ARG(prefix), STR_ARG(name)); }

static field_diff by_position(arena *a, str kind, str unit, str prefix, tokens l, tokens r, int from, const char *const *names, int named) {
  const str none = S("<missing>");
  for (int i = from; i < l.n || i < r.n; i++) {
    str x = i < l.n ? l.v[i] : none, y = i < r.n ? r.v[i] : none;
    if (str_eq(x, y)) continue;
    str column = i - from < named ? (str){names[i - from], strlen(names[i - from])} : arena_str(a, "col%d", i);
    return (field_diff){kind, unit, dotted(a, prefix, column), x, y};
  }
  return (field_diff){kind, unit, prefix, join(a, l), join(a, r)};
}

static field_diff by_key(arena *a, str unit, str prefix, tokens l, tokens r, int from) {
  str key, value, other;
  for (int i = from; i < l.n; i++) {
    if (!pair(l.v[i], &key, &value)) continue;
    lookup(l, from, l.n, key, &value);
    if (!lookup(r, from, r.n, key, &other)) return (field_diff){S("tick"), unit, dotted(a, prefix, key), value, S("<missing>")};
    if (!str_eq(value, other)) return (field_diff){S("tick"), unit, dotted(a, prefix, key), value, other};
  }
  for (int i = from; i < r.n; i++) {
    if (!pair(r.v[i], &key, &value) || lookup(l, from, l.n, key, &other)) continue;
    lookup(r, from, r.n, key, &value);
    return (field_diff){S("tick"), unit, dotted(a, prefix, key), S("<missing>"), value};
  }
  return by_position(a, S("tick"), unit, prefix, l, r, from, NULL, 0);
}

static field_diff header_line(str x, str y) {
  str head, other, left = x, right = y;
  split_once(x, &head, &left), split_once(y, &other, &right);
  return (field_diff){S("header"), S("header"), head.n ? head : S("line"), left, right};
}

static field_diff lockstep_line(arena *a, str unit, str x, str y) {
  static const char *const ENTITY[] = {"id", "name", "posX", "posY", "posZ", "motionX", "motionY", "motionZ",
                                       "yaw", "pitch", "onGround", "isDead", "fallDistance", "fire", "extra", "rng"};
  const tokens l = split(a, x), r = split(a, y);
  const str tag = l.n ? l.v[0] : r.n ? r.v[0] : S("line");
  const bool same1 = l.n > 1 && r.n > 1 && str_eq(l.v[1], r.v[1]), same2 = same1 && l.n > 2 && r.n > 2 && str_eq(l.v[2], r.v[2]);
  if (str_eq(tag, S("t"))) return by_key(a, unit, S("summary"), l, r, 2);
  if (str_eq(tag, S("setup"))) return by_key(a, unit, S("summary"), l, r, 1);
  if (str_eq(tag, S("d"))) return by_key(a, unit, S("digest"), l, r, 2);
  if (str_eq(tag, S("w"))) return by_key(a, unit, S("dimension"), l, r, 2);
  if (str_eq(tag, S("p")) && same1) return by_key(a, unit, arena_str(a, "player(%.*s)", STR_ARG(l.v[1])), l, r, 3);
  if (str_eq(tag, S("b")) && same2 && l.n > 5 && r.n > 5 && str_eq(l.v[3], r.v[3]))
    return (field_diff){S("tick"), unit, arena_str(a, "block(%.*s,%.*s,%.*s)", STR_ARG(l.v[1]), STR_ARG(l.v[2]), STR_ARG(l.v[3])),
                        arena_str(a, "%.*s:%.*s", STR_ARG(l.v[4]), STR_ARG(l.v[5])), arena_str(a, "%.*s:%.*s", STR_ARG(r.v[4]), STR_ARG(r.v[5]))};
  if (str_eq(tag, S("e")) && same1 && l.n > 2 && r.n > 2)
    return by_position(a, S("tick"), unit, arena_str(a, "entity(%.*s:%.*s)", STR_ARG(l.v[1]), STR_ARG(l.v[2])), l, r, 1, ENTITY, 16);
  if (str_eq(tag, S("h")) && same2 && l.n > 3 && r.n > 3)
    return (field_diff){S("chunk"), arena_str(a, "chunk (%.*s,%.*s)", STR_ARG(l.v[1]), STR_ARG(l.v[2])), S("setup.hash"), l.v[3], r.v[3]};
  return (field_diff){S("tick"), unit, tag, x, y};
}

/* -- Two whole traces ----------------------------------------------------------------------------------- */

static str unix_lines(arena *a, str s) { /* "\r\n" and "\r" become "\n"; no copy when there are none */
  if (!memchr(s.p, '\r', s.n)) return s;
  char *p = arena_take(a, s.n), *w = p;
  for (size_t i = 0; i < s.n; i++) {
    if (s.p[i] != '\r') *w++ = s.p[i];
    else if (*w++ = '\n', i + 1 < s.n && s.p[i + 1] == '\n') i++;
  }
  return (str){p, (size_t)(w - p)};
}

typedef struct { const char *at, *end; } reader; /* at == NULL: no more lines */

static reader lines_of(str s) {
  if (!s.n) return (reader){0};
  return (reader){s.p, s.p + s.n - (s.p[s.n - 1] == '\n')};
}

static str next_line(reader *r) {
  if (!r->at) return S("<EOF>");
  const char *nl = memchr(r->at, '\n', (size_t)(r->end - r->at));
  str line = {r->at, (size_t)((nl ? nl : r->end) - r->at)};
  r->at = nl ? nl + 1 : NULL;
  return line;
}

/* Ticks open units, and so does the setup. `unit` is "header", "setup" or the number of a tick. */
static void open_unit(str line, str *unit) {
  if (str_starts(line, S("setup ")) || str_eq(line, S("setup"))) *unit = S("setup");
  if (!str_starts(line, S("t "))) return;
  size_t from = 2, to;
  while (from < line.n && space(line.p[from])) from++;
  for (to = from; to < line.n && !space(line.p[to]);) to++;
  if (integer((str){line.p + from, to - from})) *unit = (str){line.p + from, to - from};
}

static field_diff line_diff(arena *a, str unit, str x, str y) {
  if (str_eq(unit, S("header"))) return header_line(x, y);
  return lockstep_line(a, str_eq(unit, S("setup")) ? unit : arena_str(a, "tick %.*s", STR_ARG(unit)), x, y);
}

typedef struct { char *p; size_t n; } writer;

static void put(arena *a, writer *w, str s) { /* the report is the only thing growing in its own arena */
  memcpy(arena_more(a, s.n), s.p, s.n);
  w->n += s.n;
}

static void put_line(arena *a, writer *w, str key, str value) { put(a, w, key), put(a, w, value), put(a, w, S("\n")); }

typedef struct { field_diff found[MAX_DETAILS]; size_t line[MAX_DETAILS], total; } differences;

static void compare_lines(arena *a, str x, str y, differences *d) {
  reader left = lines_of(x), right = lines_of(y);
  str unit = S("header");
  for (size_t line = 1; left.at || right.at; line++) {
    const str l = next_line(&left);
    /* An equal line including its separator needs only one search for a newline. */
    if (left.at && right.at && (size_t)(right.end - right.at) > l.n && !memcmp(l.p, right.at, l.n + 1)) {
      open_unit(l, &unit);
      right.at += l.n + 1;
      continue;
    }
    const str r = next_line(&right);
    open_unit(l.n ? l : r, &unit);
    /* Only a final or missing line could still match without the separator. */
    if ((!left.at || !right.at) && str_eq(l, r)) continue;
    if (d->total < MAX_DETAILS) d->found[d->total] = line_diff(a, unit, l, r), d->line[d->total] = line;
    d->total++;
  }
}

static str number(arena *a, size_t n) { return arena_str(a, "%zu", n); }

str diff(arena *a, str expected_label, str expected, str actual_label, str actual, bool *matched) {
  differences d;
  str line[MAX_DETAILS];
  d.total = 0, compare_lines(a, unix_lines(a, expected), unix_lines(a, actual), &d);
  const size_t shown = d.total < MAX_DETAILS ? d.total : MAX_DETAILS;
  const str total = number(a, d.total);
  for (size_t i = 0; i < shown; i++) line[i] = number(a, d.line[i]);
  *matched = !d.total;

  writer w = {a->base + a->used, 0};
  put(a, &w, S("worldline-diff 2\ndomain=server-simulation\n"));
  put_line(a, &w, S("status="), *matched ? S("MATCH") : S("DIVERGED"));
  put_line(a, &w, S("expected.label="), expected_label);
  put_line(a, &w, S("actual.label="), actual_label);
  if (*matched) return (str){w.p, w.n};
  put_line(a, &w, S("first.unit.kind="), d.found[0].kind);
  put_line(a, &w, S("first.unit="), d.found[0].unit);
  put_line(a, &w, S("first.field="), d.found[0].field);
  put_line(a, &w, S("first.line="), line[0]);
  put_line(a, &w, S("first.expected="), d.found[0].expected);
  put_line(a, &w, S("first.actual="), d.found[0].actual);
  put_line(a, &w, S("total.diffs="), total);
  for (size_t i = 0; i < shown; i++) {
    const field_diff *f = &d.found[i];
    put(a, &w, S("detail=line ")), put(a, &w, line[i]), put(a, &w, S(" [")), put(a, &w, f->unit), put(a, &w, S("] ")), put(a, &w, f->field);
    put(a, &w, S(": expected=")), put(a, &w, f->expected), put_line(a, &w, S(" actual="), f->actual);
  }
  return (str){w.p, w.n};
}
