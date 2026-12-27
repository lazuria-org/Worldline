/* Compare independent worker frames with reviewed observations. */
static J rules(void) { return O("layout", S_(pass), "conservation", S_(pass), "server", S_(pass)); }
static void layout(J a, int width, J checks) {
  need(len(a) == width, "incomplete slot view");
  EACH(v, a)
  if (!eq(text(v), "-") && ((vi != 0 && vi != 40) || !stack_count(text(v), false)))
      set(checks, "layout", S_(fail));
}
static J compare_frames(J c, J frames, J all) {
  J r = field(c, "axes"), stages = words("before pickup deposit reopen claim return probe"), first = Z;
  int ticks[] = {29, 30, num(r, "deposit"), 59, 60, 65, 69};
  need(len(frames) == 7, "incomplete timeline");
  EACH(f, frames) {
    J actors = contend(r) ? words("0 1") : L(S_(fi >= 3 && eq(s(r, "interaction"), "drop-link") ? "1" : "0"));
    J players = field(f, "players"), stock = field(f, "chest"), checks = rules(), actual = A();
    need(num(f, "tick") == ticks[fi] && size(players) == len(actors), "unexpected tick or player");
    layout(stock, 27, checks);
    int carried = 0, cursor = 0;
    EACH(a, actors) {
      J player = field(players, text(a));
      layout(player, 41, checks);
      carried += amount(sub(player, 0, 40));
      int held = stack_count(strAt(player, 40), false);
      cursor += held;
      if (fi >= 3 || !ai)
        add(actual, pair(amount(sub(player, 0, 9)), held));
    }
    J ledger = O("material", S_("4:0"), "before", get(chest, "items"), "stored", N(amount(stock)), "carried",
                 N(carried), "cursor", N(cursor), "ground", N(0));
    T state = criterion("conservation", field(profiles, "chest"), ledger);
    need(!eq(state, open_state), "material judge did not answer");
    set(checks, "conservation", S_(state));
    J expected = item(field(c, "observations"), fi);
    if (!same(actual, expected))
      set(checks, "server", S_(fail));
    KEY(k, checks) if (eq(s(checks, k), fail)) {
      set(all, k, S_(fail));
      if (first == Z)
        first = O("axes", r, "script", field(c, "script"), "trace", item(field(c, "traces"), 0), "tick",
                  N(ticks[fi]), "stage", item(stages, fi), "rule", S_(k), "ledger", ledger, "actors",
                  sub(actors, 0, len(actual)), "expected", expected, "actual", actual);
    }
  }
  return first;
}
static J trial(J cases, T fault, J seen) {
  J scripts = A();
  EACH(c, cases) add(scripts, S_(script(field(c, "axes"))));
  J frames = worker(O("scripts", scripts, "fault", S_(fault))), checks = rules(), first = Z;
  int failed = 0;
  need(len(cases) && len(frames) == len(cases), "worker missed an input");
  EACH(c, cases) {
    J row = item(frames, ci);
    T key = s(c, "script");
    need(eq(key, s(row, "script")), "substituted script");
    J witness = compare_frames(c, field(row, "frames"), checks);
    set(seen, key, witness);
    if (witness != Z) {
      failed++;
      if (first == Z)
        first = witness;
    }
  }
  return O("cases", N(len(cases)), "checkpoints", N(7 * len(cases)), "checks", checks, "failed", N(failed),
           "first", first, "observations", S_(hash(fmt("%s\n", dump(frames, 0)))));
}
static J single(J map, T k, T fault) { return field(trial(L(field(map, k)), fault, D()), "first"); }
static J reduce_fault(J map, T fault, J first, J seen, J control) {
  EACH(r, reductions(field(first, "axes"))) {
    T k = script_key(r);
    if (!get(seen, k))
      set(seen, k, single(map, k, fault));
    J w = field(seen, k);
    if (w == Z || !eq(s(w, "stage"), s(first, "stage")) || !eq(s(w, "rule"), s(first, "rule")))
      continue;
    if (*fault)
      need((get(control, k) ? get(control, k) : single(map, k, "")) == Z, "control already fails");
    J again = single(map, k, fault);
    need(same(again, w), "unstable disagreement");
    int i = indexof(select_rows(true, 0, 0), r);
    set(again, "confirmed", B(1));
    set(again, "index", N(i));
    set(again, "replay", S_(fmt("./wl compose --case %d%s%s", i, *fault ? " --plant " : "", fault)));
    return again;
  }
  stop("failure did not repeat");
}
static T calibration(T f, J cases, J seen) {
  bool loss = eq(f, "loss"), order = eq(f, "order"), any = false;
  EACH(c, cases) {
    J r = field(c, "axes"), w = field(seen, s(c, "script"));
    bool active = loss ? eq(s(r, "storage"), "save") : contend(r) && (!order || num(r, "x") == 96);
    if (!active) {
      if (w != Z)
        return fail;
      continue;
    }
    any = true;
    if (w == Z || !eq(s(w, "stage"), loss ? "reopen" : "claim") ||
        !eq(s(w, "rule"), order ? "server" : "conservation"))
      return fail;
    if (order) {
      J a = field(w, "expected");
      if (len(a) != 2 || !same(field(w, "actual"), L(at(a, 1), at(a, 0))))
        return fail;
    }
    J ledger = field(w, "ledger");
    if (eq(f, "stale") && num(ledger, "cursor") != 2 * num(chest, "items"))
      return fail;
    if (loss) {
      STRS(k, "stored", "carried", "cursor") if (num(ledger, k)) return fail;
    }
  }
  return any ? pass : open_state;
}
static J capture_rows(J rows);
static J composition(J rows, T fault, bool calibrate, bool live) {
  J faults = words("order stale loss");
  need(!*fault || (!calibrate && has(faults, fault)), "unknown or conflicting fault");
  J d = matrix(NULL), map = indexed(d), inputs = A(), cases = A();
  KEY(k, map) need(eq(checkpoint(get(map, k)), pass), "invalid game evidence");
  EACH(r, rows) {
    T k = script_key(r);
    need(!has(inputs, k), "duplicate scenario");
    add(inputs, S_(k));
    add(cases, field(map, k));
  }
  if (live) {
    J fresh = capture_rows(rows);
    verify(fresh, rows);
    need(same(field(fresh, "identity"), field(d, "identity")), "live oracle changed");
    if (!same(field(fresh, "cases"), cases)) {
      result = 1;
      return O("scope", S_("live server repeats"), "disagreement", S_("stored answers changed"));
    }
  }
  T store = path(cap, "examples/storage/capsules");
  J artifacts = O("slots", S_(filehash(path(root, "capsules/slots/slots.c"))), "transfer+allowance",
                  S_(hash(fmt("%s%s", filehash(path(store, "transfer/transfer.c")),
                              filehash(path(store, "allowance/allowance.c"))))),
                  "chamber", S_(filehash(path(root, "capsules/chamber/chamber.c"))), "handoffs",
                  S_(filehash(env("WL_EXEC"))));
  J report = O("scope", S_("vanilla b1.7.3 chest, compatible stacks, no drops, in-memory reopen"), "oracle",
               field(d, "identity"), "source", S_(live ? "live and pinned" : "pinned"), "inputs", inputs,
               "artifacts", artifacts),
    control = D(), clean = trial(cases, "", control);
  set(report, "control", clean);
  result = 0;
  if (num(clean, "failed")) {
    set(clean, "reduced", reduce_fault(map, "", field(clean, "first"), control, control));
    result = 1;
  } else if (calibrate || *fault) {
    J trials = D(), states = A(), names = calibrate ? faults : L(S_(fault));
    EACH(name, names) {
      T k = text(name);
      J seen = D(), t = trial(cases, k, seen), detection = S_(calibration(k, cases, seen));
      add(states, detection);
      set(t, "detection", detection);
      if (get(t, "first") != Z)
        set(t, "reduced", reduce_fault(map, k, get(t, "first"), seen, control));
      set(trials, k, t);
    }
    if (calibrate) {
      set(report, "calibration", trials);
      result = verdict(states);
    } else {
      J exp = field(trials, fault);
      set(report, "plant", S_(fault));
      set(report, "experiment", exp);
      result = num(exp, "failed") ? 1 : 2;
    }
  }
  set(report, "verdict", S_(status(result)));
  return report;
}
