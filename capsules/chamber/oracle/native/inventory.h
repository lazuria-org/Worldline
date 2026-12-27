/* Server/client projection. Every leg must be complete, including the interrupted load. */
#define SERVER_JAR "033a127e4a25a60b038f15369c89305a3d53752242a1cff11ae964954e79ba4d"
#define CLIENT_JAR "af1fa04b8006d3ef78c7e24f8de4aa56f439a74d7f314827529062d5bab6db4c"
static bool hexadecimal(T h) { return h && strlen(h) == 64 && strspn(h, "0123456789abcdef") == 64; }
static J sub(J a, int first, int end) {
  need(first >= 0 && first <= end && end <= len(a), "invalid range");
  J r = A();
  for (int i = first; i < end; i++)
    add(r, at(a, i));
  return r;
}
static J concat(J a, J b) {
  J r = clone(a);
  need(!json_array_extend(r, b), "array required");
  return r;
}
static J copies(int n, J v) {
  J a = A();
  while (n-- > 0)
    add(a, v);
  return a;
}
static int stack_count(T v, bool specific) {
  if (eq(v, "-"))
    return 0;
  J p = split(v, ":");
  need(len(p) == 3, "malformed stack");
  EACH(f, p) need(*text(f) && !text(f)[strspn(text(f), "0123456789")], "malformed stack");
  I id = integer(strAt(p, 0)), n = integer(strAt(p, 1)), meta = integer(strAt(p, 2));
  need(id >= 1 && id <= 65535 && n >= 1 && n <= 64 && meta <= 65535, "invalid stack");
  bool material = prefix(v, "4:") && suffix(v, ":0");
  need(!specific || material, "unexpected stack");
  return material ? (int)n : 0;
}
static J inventory(T v, int n) {
  J a = split(v, ",");
  need(n < 0 || len(a) == n, "wrong number of slots");
  EACH(x, a) stack_count(text(x), false);
  return a;
}
static int amount(J a) {
  int sum = 0;
  EACH(x, a) sum += stack_count(text(x), false);
  return sum;
}
int slots_main(int argc, char **argv);
static J step(J state, int slot) {
  need(len(state) == 68, "expected 68 slots");
  char *args0[72] = {"slots", "left", fmt("%d", slot)};
  EACH(v, state) args0[vi + 3] = (char *)text(v);
  char buf[2048] = {0};
  FILE *old = stdout, *f = fmemopen(buf, sizeof buf, "w");
  need(f, "cannot open slot stream");
  stdout = f;
  int rc = slots_main(71, args0);
  stdout = old;
  finish(f);
  T e = strchr(buf, '\n');
  need(!rc && e && !e[1], "incomplete inventory projection");
  return inventory(slice(buf, e - buf), 68);
}
static J wire_legs(J d) {
  J session = field(d, "session"), id = field(session, "identity"), legs = field(session, "legs");
  T h = hash(dump(session, JSON_SORT_KEYS));
  need(same(d, O("session", session, "runs", L(S_(h), S_(h)))), "corrupted repeat");
  need(eq(s(id, "client"), CLIENT_JAR) && eq(s(id, "server"), SERVER_JAR) && num(id, "protocol") == 1 &&
           eq(s(id, "official"), s(field(data("chest.evidence.json"), "identity"), "official")) &&
           prefix(s(id, "tools"), "openjdk version \"21.") && hexadecimal(s(id, "wire")) && size(legs) == 4,
       "wrong wire scope");
  return legs;
}
static void observe(J states, T k, J row) {
  add(field(states, k), S_(criterion(k, O("material", S_("4:0"), "budget", N(0)), row)));
}
static void equal_slot(J states, J a, J b) { add(field(states, "slots"), S_(same(a, b) ? pass : fail)); }
static J wire_grade(J d, bool live) {
  J legs = wire_legs(d), states = D(), saved = NULL;
  STRS(k, "conservation", "synchronization", "persistence", "isolation", "recovery", "stability", "slots")
  set(states, k, A());
  int ticks = 0, points = 0;
  STRS(phase, "deposit", "interrupt", "withdraw", "verify") {
    J leg = field(legs, phase), server = array(field(leg, "server")), client = array(field(leg, "client")),
      header = words(strAt(server, 0));
    need(len(header) == 3 && eq(strAt(header, 0), "start"), "missing world load");
    J start = inventory(strAt(header, 1), 27), sentinel = copies(26, S_("-"));
    add(sentinel, S_("1:3:0"));
    observe(states, "isolation",
            O("neighbor_before", sentinel, "neighbor_after", inventory(strAt(header, 2), 27)));
    if (eq(phase, "interrupt")) {
      need(len(server) == 1 && !len(client), "interruption after login");
      observe(states, "recovery", O("committed", sub(saved, 0, 27), "recovered", start));
      continue;
    }
    if (saved)
      observe(states, "persistence",
              O("saved", sub(saved, 0, 27), "restored", start, "operation", S_("restart")));
    J timeline = D();
    I last = -1;
    EACH(line, server) if (linei) {
      J f = words(text(line));
      I tick = integer(strAt(f, 0));
      need(len(f) == 5 && tick >= 0 && tick <= INT_MAX && (last < 0 || tick == last + 1), "gap in timeline");
      last = tick;
      J tile = inventory(strAt(f, 1), 27), actor = inventory(strAt(f, 2), 41),
        drops = inventory(strAt(f, 4), -1);
      need(eq(strAt(drops, 0), "-"), "malformed ground");
      ticks++;
      set(timeline, strAt(f, 0), L(tile, actor, N(len(drops) - 1)));
      observe(states, "conservation",
              O("material", S_("4:0"), "before", N(8), "stored", N(amount(tile)), "carried",
                N(amount(sub(actor, 0, 40))), "cursor", N(amount(sub(actor, 40, 41))), "ground",
                N(amount(drops))));
      observe(states, "isolation",
              O("neighbor_before", sentinel, "neighbor_after", inventory(strAt(f, 3), 27)));
    }
    J idle = A(), expected = saved,
      labels =
          words(eq(phase, "verify") ? "open idle1 idle2 idle3" : "open cursor settled idle1 idle2 idle3");
    need(len(client) == len(labels), "missing client points");
    last = -1;
    bool deposit = eq(phase, "deposit");
    EACH(line, client) {
      J f = words(text(line));
      T label = strAt(f, 0);
      I tick = integer(strAt(f, 1));
      J point = get(timeline, strAt(f, 1));
      need(len(f) == 4 && eq(label, strAt(labels, linei)) && tick > last && point,
           "out of order client point");
      last = tick;
      J actual = concat(item(point, 0), item(point, 1)), actor = inventory(strAt(f, 3), 41);
      observe(states, "synchronization",
              O("server", actual, "client", concat(inventory(strAt(f, 2), 27), actor)));
      points++;
      if (eq(label, "open")) {
        equal_slot(states, start, item(point, 0));
        if (deposit) {
          equal_slot(states, copies(27, S_("-")), item(point, 0));
          equal_slot(states, S_("4:8:0"), item(actor, 1));
          expected = actual;
        } else {
          observe(states, "persistence", O("saved", saved, "restored", actual, "operation", S_("restart")));
          if (eq(phase, "withdraw"))
            observe(states, "recovery", O("committed", saved, "recovered", actual));
        }
      } else if (eq(label, "cursor") || eq(label, "settled"))
        expected = step(expected, deposit == eq(label, "cursor") ? 28 : 0);
      else
        add(idle, item(point, 2));
      equal_slot(states, expected, actual);
    }
    observe(states, "stability", O("samples", idle));
    saved = expected;
  }
  J out = D();
  KEY(k, states) set(out, k, S_(status(verdict(get(states, k)))));
  result = verdict(out);
  return O(
      "scope",
      S_("official client and server, inventory and visible chest, 4:0, restart and interrupted restore"),
      "ticks", N(ticks), "checkpoints", N(points), "positions", N(68), "criteria", out, "stability",
      S_("loaded dropped item entities at three idle points per leg, budget zero"), "receipt",
      item(field(d, "runs"), 0), "mode", S_(live ? "live" : "pinned"));
}
