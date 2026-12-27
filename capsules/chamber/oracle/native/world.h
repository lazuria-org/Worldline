/* Generate questions from the reviewed vocabulary, never game answers. */
#define SEED 17320110707LL
static T replay_dir(void) { return path(root, "capsules/replay/oracle"); }
static T fingerprint(J o) { return hash(canonical(o)); }
static J reverse(J a) {
  J out = A();
  for (int i = len(a); i > 0; i--)
    add(out, at(a, i - 1));
  return out;
}
static T link_name(T a, T b) { return strcmp(a, b) < 0 ? fmt("%s+%s", a, b) : fmt("%s+%s", b, a); }
static T point(int *p) { return fmt("%d %d %d", p[0], p[1], p[2]); }
typedef struct {
  J groups, rules, pilot, reserve;
  bool full;
  int slot[256];
} generator;
static int slot(generator *g, int id) {
  need(id >= 0 && id < 256 && g->slot[id] > 0, "unknown block");
  return g->slot[id] - 1;
}
static T render(generator *g, J actors, J row, J probes) {
  T name = strAt(actors, 0);
  if (eq(name, "boundary")) {
    T face = s(row, "face"), op = s(row, "action"), dir = strchr("xyz", *face);
    need(dir && *face, "bad face");
    int i = *face == 'x' ? 0 : *face == 'y' ? 1 : 2, p[3] = {8, 62, 8};
    bool low = suffix(face, "-");
    p[i] = i == 1 ? (low ? 0 : 127) : (low ? -32 : 47);
    T inside = point(p);
    p[i] += low ? -1 : 1;
    T outside = point(p);
    bool rev = eq(s(row, "order"), "outside first"), m = eq(op, "m"), u = eq(op, "u");
    T setup = m || u ? fmt("f%s 0 0 0 %d 0", inside, slot(g, m ? 35 : 73)) : "";
    T end = m ? " 5" : u ? "" : fmt(" %d%s", slot(g, 1), eq(op, "p") ? " 0" : "");
    add(probes, O("effect", S_(fmt("inside %s", op)), "cell",
                  S_(fmt(" %s %s", inside,
                         m   ? "35 5"
                         : u ? "74 0"
                             : "1 0"))));
    return fmt("w1 1%sl%s%s%s%s%s%s", setup, op, rev ? outside : inside, end, op, rev ? inside : outside,
               end);
  }
  int x = num(row, "x");
  T start = fmt("w%lld 1", num(row, "seed"));
  if (eq(name, "snowfall")) {
    add(probes, O("effect", S_("snowfall")));
    return fmt("%sy6000 %lld 200 0 200f-32 0 -32 79 60 79 %d 0la%d 61 8t%lld", start, num(row, "raining"),
               slot(g, 1), x, num(row, "ticks"));
  }
  int y = num(row, "height");
  T str = fmt("%sf-32 0 -32 79 %d 79 %d 0f%d %d 8 %d 0 0 %d 0l", start, y - 2, slot(g, 1), x, y - 1,
              len(actors) - 1, slot(g, 3));
  J actions = A();
  EACH(v, actors) {
    J f = field(get(g->rules, "actors"), text(v));
    int block = num(f, "block");
    str = fmt("%sp%d %d 8 %d 0", str, x, y, slot(g, block));
    if (eq(s(f, "trigger"), "use"))
      add(actions, S_(fmt("u%d %d 8", x, y)));
    else {
      need(eq(s(f, "trigger"), "remove support"), "unknown block action");
      add(actions, S_(fmt("p%d %d 8 %d 0", x, y - 1, slot(g, 0))));
    }
    add(probes, O("effect", field(f, "effect"), "x", N(x), "y", N(y), "block", N(block)));
    x++;
  }
  if (num(row, "wait"))
    str = fmt("%st%lld", str, num(row, "wait"));
  if (eq(json_string_value(get(row, "order")), "reverse"))
    actions = reverse(actions);
  return fmt("%s%st4", str, join(actions, ""));
}
static void group(generator *g, J actors, J edges, J dims) {
  if (!len(edges))
    return;
  T name = join(actors, "+");
  set(g->groups, name, O("interactions", edges, "axes", dims));
  J pilot = plans(dims, false), rows = clone(pilot);
  if (g->full) {
    EACH(r, plans(dims, true)) unique(rows, r);
  }
  EACH(r, rows) {
    J probes = A();
    T str = render(g, actors, r, probes);
    bool first = ri < (size_t)len(pilot);
    add(first ? g->pilot : g->reserve, O("group", S_(name), "axes", r, "script", S_(str), "probes", probes,
                                         "phase", S_(first ? "pilot" : "reserve")));
  }
}
static J world_batch(void) {
  J ruleset = data("world_moments.json"), features = field(ruleset, "actors"),
    all = sorted(concat(keys(features), words("play cells day drop")));
  J names = len(flag("auto")) ? sorted(flag("auto")) : all, active = A(), edges = A();
  T graph = fingerprint(L(ruleset, names)), palette = trim(readfile(path(replay_dir(), "tank/palette")));
  generator g = {
      .groups = D(), .rules = ruleset, .pilot = A(), .reserve = A(), .full = flag("all") || flag("case")};
  EACH(v, words(palette)) {
    J bits = split(text(v), ":");
    I id = integer(strAt(bits, 0)), n = integer(strAt(bits, 1));
    need(len(bits) == 2 && id >= 0 && id < 256 && !g.slot[id] && n >= 1 && n <= 16, "invalid palette");
    g.slot[id] = vi + 1;
  }
  EACH(a, names) {
    T name = text(a);
    need(has(all, name) && indexof(names, a) == (int)ai, "unknown or duplicate world subject");
    EACH(b, names) if (ai < bi) add(edges, S_(link_name(name, text(b))));
    if (!get(features, name))
      continue;
    add(active, a);
    J links = A();
    EACH(p, field(get(features, name), "partners"))
    if (has(names, text(p)))
      add(links, S_(link_name(name, text(p))));
    group(&g, L(a), links, get(ruleset, "axes"));
  }
  EACH(a, active) EACH(b, active) if (ai < bi) {
    J dims = clone(get(ruleset, "axes"));
    set(dims, "order", words("forward reverse"));
    group(&g, L(a, b), L(S_(link_name(text(a), text(b)))), dims);
  }
  if (has(edges, "day+snow"))
    group(&g, L(S_("snowfall")), L(S_("day+snow")), get(ruleset, "weather"));
  if (has(edges, "cells+play"))
    group(&g, L(S_("boundary")), L(S_("cells+play")), get(ruleset, "edges"));
  J moments = concat(g.pilot, g.reserve);
  need(len(moments), "no supported world interaction");
  EACH(m, moments) {
    set(m, "index", N(mi));
    set(m, "key", S_(fingerprint(L(S_(graph), S_(palette), field(m, "script")))));
  }
  if (flag("case")) {
    J m = item(moments, count("case", 0));
    moments = L(m);
    T k = s(m, "group");
    g.groups = O(k, field(g.groups, k));
  }
  J outside = A();
  EACH(e, edges) {
    bool used = false;
    KEY(k, g.groups) if (has(field(get(g.groups, k), "interactions"), text(e))) used = true;
    if (!used)
      add(outside, e);
  }
  J batch = O("scope", S_("vanilla tank traces only"), "graph", S_(graph), "game", field(ruleset, "game"),
              "palette", S_(palette), "groups", g.groups, "questions", N(len(moments)), "moments", moments,
              "outside", sorted(outside));
  set(batch, "key", S_(fingerprint(batch)));
  return batch;
}
static J probe(T name, J inputs, bool live) {
  T dir = replay_dir();
  J table = D(), seen = D();
  EACH(line, lines(fmt("%s/%s.tsv", dir, name))) {
    J row = split(text(line), "\t");
    T k = strAt(row, 0);
    need(len(row) == 2 && *k && hexadecimal(strAt(row, 1)) && !get(table, k), "malformed replay record");
    set(table, k, item(row, 1));
  }
  T subset = scratch("subset.tsv");
  FILE *file = create(subset);
  need(len(inputs), "empty request");
  EACH(v, inputs) {
    T k = text(v);
    need(!get(seen, k), "duplicate request");
    set(seen, k, B(1));
    fprintf(file, "%s\t%s\n", k, s(table, k));
  }
  finish(file);
  if (!live) {
    result = 2;
    return O("verdict", S_(open_state), "questions", N(len(inputs)), "reason",
             S_("plan only, use --live for two official runs"));
  }
  T out = scratch("report");
  result = run(L(S_("timeout"), S_("510"), S_(path(dir, "run.sh")), S_(name), S_(binary("replay")), S_(tmp),
                 S_(subset)),
               NULL, NULL, out, NULL);
  need(result == 0 || result == 1, "missing or unstable game evidence");
  J d = load(out);
  need(num(d, "questions") == len(inputs) && num(d, "runs") == 2 && eq(s(d, "verdict"), status(result)),
       "invalid native report");
  set(d, "pins", S_(filehash(path(dir, "pins.sha256"))));
  return d;
}
static J terrain(bool full, bool live, bool plan_only) {
  int side = full ? 25 : 3;
  if (plan_only)
    return O("seed", N(SEED), "side", N(side), "chunks", N(side * side));
  J inputs = A();
  for (int i = -side / 2; i <= side / 2; i++)
    for (int j = -side / 2; j <= side / 2; j++)
      add(inputs, S_(fmt("%lld %d %d", SEED, i, j)));
  J out = probe("terrain", inputs, live);
  set(out, "scope", S_("official pre-growth terrain only"));
  set(out, "seed", N(SEED));
  return out;
}
static void increment(J o, T k) { set(o, k, N(json_integer_value(get(o, k)) + 1)); }
static T next_frame(str *b) {
  uint32_t n;
  need(b->n >= 4, "truncated frame");
  memcpy(&n, b->p, 4);
  need(n && n <= 64 * 1024 * 1024 && n <= b->n - 4 && !memchr(b->p + 4, 0, n), "invalid frame size");
  T v = slice(b->p + 4, n);
  b->p += 4 + n;
  b->n -= 4 + n;
  return v;
}
static bool effect(J p, T trace) {
  T k = s(p, "effect");
  if (prefix(k, "inside "))
    return strstr(trace, fmt("\n%s\n", s(p, "cell"))) != NULL;
  if (eq(k, "snowfall"))
    return strstr(trace, " 78 0\n") != NULL;
  I x = num(p, "x"), y = num(p, "y"), b = num(p, "block");
  if (eq(k, "item")) {
    T part = fmt(" %lld 1 0\n", b);
    for (T q = trace; (q = strstr(q, "+ item ")); q += 7) {
      T end = strchr(q, '\n');
      if (end && end + 1 - q >= (long)strlen(part) && !memcmp(end + 1 - strlen(part), part, strlen(part)))
        return true;
    }
    return false;
  }
  if (eq(k, "lit ore"))
    return strstr(trace, fmt("\n %lld %lld 8 74 0\n", x, y)) != NULL;
  if (eq(k, "layer removed"))
    return strstr(trace, fmt("\n %lld %lld 8 %lld 0\n", x, y, b)) &&
           strstr(trace, fmt("\n %lld %lld 8 0 0\n", x, y));
  need(eq(k, "fall"), "unknown observation");
  return strstr(trace, "+ sand ") || strstr(trace, fmt("\n %lld %lld 8 %lld 0\n", x, y - 1, b));
}
static void complete_trace(T script_, T trace) {
  static regex_t head, detail;
  static bool init;
  if (!init) {
    need(!regcomp(
             &head,
             "^[lpqmut] [0-9a-f]+ [0-9a-f]+ -?[0-9]+ -?[0-9]+ [0-9]+ [0-9]+[+-] [0-9]+[+-] [0-9]+ [0-9a-f]+$",
             REG_EXTENDED | REG_NOSUB) &&
             !regcomp(
                 &detail,
                 "^( -?[0-9]+( -?[0-9]+){4}|[=*] [0-9]+ [0-9a-f]+|[+] (item|sand|lightning)( [0-9a-f-]+)+)$",
                 REG_EXTENDED | REG_NOSUB),
         "invalid trace grammar");
    init = true;
  }
  need(suffix(trace, "\n") && !strchr(trace, '\r'), "truncated response");
  char expected[4096];
  int n = 0, i = 0;
  for (T t = script_; *t; t++)
    if (strchr("lpqmut", *t)) {
      long times = *t == 't' ? strtol(t + 1, NULL, 10) : 1;
      need(times >= 0 && times < 4096 - n, "invalid action");
      while (times--)
        expected[n++] = *t;
    }
  char *copy = fmt("%s", trace), *q;
  while ((q = strsep(&copy, "\n")) && copy) {
    if (!regexec(&head, q, 0, NULL, 0))
      need(i < n && *q == expected[i++], "unexpected checkpoint");
    else
      need(!regexec(&detail, q, 0, NULL, 0), "malformed detail");
  }
  need(n && n == i, "incomplete game trace");
}
static J world_identity(T palette) {
  T dir = path(replay_dir(), "tank");
  need(eq(filehash(path(env("WL_GAME"), "local/workspaces/b1.7.3/jars/minecraft_server.jar")), SERVER_JAR),
       "wrong game JAR");
  J driver = O("ask.sh", S_(filehash(path(dir, "ask.sh"))));
  EACH(v, children(dir))
  if (prefix(text(v), "Tank") && suffix(text(v), ".java"))
    set(driver, text(v), S_(filehash(path(dir, text(v)))));
  return O("jar", S_(SERVER_JAR), "runtime",
           S_(fmt("official server b1.7.3, jar 033a127e4a25a60b, Java 1.8.0_514-b01, tank of %s", palette)),
           "driver", driver);
}
static J world(void) {
  need(!flag("graph") && !flag("suggest") && !flag("template") && !flag("observations") && !flag("plant") &&
           !flag("calibrate") && !(flag("live") && flag("plan")),
       "invalid Moment options");
  J batch = world_batch(), moments = get(batch, "moments"), inputs = A();
  bool live = flag("live");
  if (flag("plan")) {
    if (flag("scripts")) {
      T dir = opt("scripts", "");
      need(!mkdir(dir, 0700), "cannot create script directory");
      EACH(m, moments) {
        FILE *f = create(fmt("%s/%05lld", dir, num(m, "index")));
        fputs(s(m, "script"), f);
        finish(f);
      }
    }
    set(batch, "mode", S_("questions only"));
    return batch;
  }
  EACH(m, moments) add(inputs, field(m, "script"));
  J who = live ? world_identity(s(batch, "palette")) : Z, report = probe("world", inputs, live);
  set(report, "batch", get(batch, "key"));
  set(report, "oracle", who);
  set(report, "scope", S_("official server replay against stored official digests"));
  if (result)
    return report;
  need(same(who, world_identity(s(batch, "palette"))), "driver changed during replay");
  str b = mapped(path(tmp, "forward.out")), left = b;
  need(eq(next_frame(&left), s(who, "runtime")), "runtime changed");
  J groups = D(), missing = D();
  EACH(m, moments) {
    T key = s(m, "group");
    if (!get(groups, key))
      set(groups, key, O("questions", N(0), "effects", D()));
    J group_ = get(groups, key), effects = get(group_, "effects");
    increment(group_, "questions");
    T trace = next_frame(&left);
    complete_trace(s(m, "script"), trace);
    EACH(p, field(m, "probes")) {
      T name = s(p, "effect");
      if (!get(effects, name))
        set(effects, name, N(0));
      if (effect(p, trace))
        increment(effects, name);
    }
  }
  need(!left.n, "extra game response");
  release(b);
  KEY(k, groups) {
    J counts = field(get(groups, k), "effects"), absent = A();
    KEY(e, counts) if (!num(counts, e)) add(absent, S_(e));
    if (len(absent))
      set(missing, k, absent);
  }
  result = size(missing) ? 2 : 0;
  set(report, "groups", groups);
  set(report, "unobserved", missing);
  set(report, "verdict", S_(status(result)));
  return report;
}
