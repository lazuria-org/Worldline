/* Evidence is read independently of the proposed projection. */
static void scope(J d) {
  need(num(d, "schema") == 1 && eq(s(d, "game"), "b1.7.3") && eq(s(d, "variant"), "vanilla"), "wrong scope");
}
static J suite(J id, J cases) {
  J d = O("schema", N(1), "game", field(chest, "game"), "variant", field(chest, "variant"));
  if (id)
    set(d, "identity", id);
  set(d, "cases", cases);
  return d;
}
static J indexed(J d) {
  J out = D();
  EACH(c, array(field(d, "cases"))) {
    T k = s(c, "script");
    need(!get(out, k), "duplicate script");
    set(out, k, c);
  }
  return out;
}
static bool contend(J r) { return eq(s(r, "interaction"), "contend"); }
static void validate(J c) {
  J p = field(c, "observations");
  need(len(p) == 7, "seven observations required");
  EACH(point, p) {
    need(len(point) == (pointi >= 3 && contend(field(c, "axes")) ? 2 : 1), "missing actor");
    EACH(pair, point) {
      need(len(pair) == 2, "invalid checkpoint");
      EACH(v, pair) need(number(v) >= 0 && number(v) <= 64, "invalid checkpoint");
    }
  }
}
static void verify(J d, J rows) {
  scope(d);
  J id = field(d, "identity"), cases = field(d, "cases");
  T off = s(id, "official"), last = strrchr(off, ' ');
  need(eq(s(id, "jar"), SERVER_JAR) && prefix(off, "official server b1.7.3, Java ") && last &&
           hexadecimal(last + 1) && hexadecimal(s(id, "mapped")) && len(cases) == len(rows),
       "wrong evidence scope");
  EACH(c, cases) {
    J traces = field(c, "traces"), r = field(c, "axes");
    need(same(r, item(rows, ci)) && eq(s(c, "script"), script_key(r)) && len(traces) == 4 &&
             hexadecimal(strAt(traces, 0)) && same(traces, copies(4, item(traces, 0))),
         "missing or conflicting reference");
    validate(c);
  }
}
static J reference(void) {
  J d = data("chest.evidence.json");
  verify(d, select_rows(false, 0, 0));
  return d;
}
static J matrix(J extra) {
  J ref = reference(), more = extra ? extra : data("matrix.evidence.json");
  scope(more);
  need(same(field(ref, "identity"), field(more, "identity")), "incompatible matrix");
  J map = indexed(more);
  if (!extra)
    EACH(c, get(ref, "cases")) {
      T k = s(c, "script");
      need(!get(map, k), "repeated case");
      set(map, k, c);
    }
  J rows = select_rows(true, 0, 0), cases = A();
  need(size(map) == len(rows), "incomplete matrix");
  EACH(r, rows) add(cases, field(map, script_key(r)));
  J d = suite(field(ref, "identity"), cases);
  verify(d, rows);
  return d;
}
static J pair(I a, I b) { return L(N(a), N(b)); }
static T point_balance(I n, J point) {
  I held = 0, cursor = 0;
  EACH(p, point) {
    held += number(item(p, 0));
    cursor += number(item(p, 1));
  }
  return balance(L(N(n), N(0), N(0), N(0), N(held), N(cursor), N(0)));
}
static T checkpoint(J c) {
  J p = field(c, "observations");
  I n = num(chest, "items");
  J empty = pair(0, 0), claim = item(p, 4), returned = A();
  if (!same(at(p, 0), L(pair(n, 0))) || !same(at(p, 1), L(pair(0, n))) || !same(at(p, 2), L(empty)) ||
      !same(at(p, 3), copies(len(at(p, 3)), empty)))
    return fail;
  int picked = 0;
  T moved = point_balance(n, claim);
  if (!eq(moved, pass))
    return moved;
  EACH(v, claim) {
    if (same(v, pair(0, n)))
      picked++;
    else if (!same(v, empty))
      return fail;
    add(returned, pair(number(item(v, 1)), 0));
  }
  if (picked != 1 || !same(at(p, 5), returned) || !same(at(p, 6), returned))
    return fail;
  return point_balance(n, item(p, 6));
}
static J replay(J candidate, J rows) {
  J saved = reference();
  if (candidate) {
    verify(candidate, rows);
    need(same(field(saved, "identity"), field(candidate, "identity")), "oracle identity changed");
  }
  J ref = indexed(saved), cases = indexed(candidate ? candidate : saved), states = A();
  KEY(k, ref) need(get(cases, k), "missing regression");
  KEY(k, cases) {
    J c = get(cases, k);
    add(states, S_(get(ref, k) && !same(get(ref, k), c) ? fail : checkpoint(c)));
  }
  result = verdict(states);
  return O("scope", S_("seven server checkpoints per case, vanilla b1.7.3"), "mode",
           S_(candidate ? "live" : "pinned"), "pinned", N(size(ref)), "new", N(size(cases) - size(ref)),
           "results", states);
}
static J evaluate(J candidate, J full) {
  J saved = reference();
  if (full) {
    J check = replay(full, select_rows(true, 0, 0));
    if (result)
      return check;
    saved = full;
  }
  scope(candidate);
  J ref = indexed(saved), cases = indexed(candidate), out = D();
  need(size(cases) == size(ref), "incomplete candidate");
  KEY(k, ref) {
    J c = field(cases, k), r = get(ref, k);
    need(same(field(c, "axes"), field(r, "axes")), "wrong scenario");
    validate(c);
    set(out, k, S_(same(field(c, "observations"), field(r, "observations")) ? checkpoint(c) : fail));
  }
  result = verdict(out);
  return O("scope", S_("candidate checkpoints only"), "results", out);
}
static bool detects(J c) {
  J other = json_deep_copy(c);
  need(!json_array_set(item(item(field(other, "observations"), 4), 1), 1, field(chest, "items")),
       "missing actor");
  return eq(checkpoint(other), fail);
}
static J reductions(J r) {
  J base = D(), ks = A(), out = A();
  KEY(k, axes) {
    J v = item(get(axes, k), 0);
    set(base, k, v);
    if (!same(v, get(r, k)))
      add(ks, S_(k));
  }
  need(len(ks) < 16, "too many axes");
  for (int n = 0; n <= len(ks); n++)
    for (int m = 0; m < (1 << len(ks)); m++)
      if (__builtin_popcount(m) == n) {
        J row = clone(base);
        EACH(k, ks) if (m & (1 << ki)) set(row, text(k), field(r, text(k)));
        add(out, row);
      }
  return out;
}
static bool trigger(J r) { return contend(r) && num(r, "x") % 16 == 0; }
static J regression(void) {
  J saved = reference(), out = O("fault", S_("planted duplicate credit"), "rejected", B(0));
  EACH(c, get(saved, "cases")) {
    need(eq(checkpoint(c), pass), "reference fails");
    J r = field(c, "axes");
    if (!trigger(r) || !detects(c))
      continue;
    EACH(small, reductions(r)) if (trigger(small)) {
      J reduced = get(indexed(saved), script_key(small));
      bool ok = reduced && eq(checkpoint(reduced), pass) && detects(reduced);
      set(out, "rejected", B(1));
      set(out, "witness", r);
      set(out, "trace", item(get(c, "traces"), 0));
      set(out, "reduced_trigger", small);
      set(out, "reduced_trigger_confirmed", B(ok));
      set(out, "reduced_trace", reduced ? item(get(reduced, "traces"), 0) : Z);
      result = ok ? 0 : 2;
      return out;
    }
  }
  result = 1;
  return out;
}
static J coverage(J extra) {
  J d = matrix(extra), report = replay(d, select_rows(true, 0, 0));
  if (result)
    return report;
  J p = field(profiles, "chest"), states = D(), counts = D(), inside = D();
  EACH(k, assign(p)) set(states, text(k), S_(open_state));
  EACH(c, get(d, "cases"))
  if (num(get(c, "axes"), "x") == 94) set(inside, canonical(get(c, "axes")), get(c, "observations"));
  EACH(c, get(d, "cases")) {
    J row = field(c, "axes"), obs = O("determinism", O("runs", get(c, "traces"))),
      points = get(c, "observations");
    if (contend(row)) {
      J accepted = A();
      EACH(v, item(points, 4)) add(accepted, item(v, 1));
      set(obs, "concurrency", O("accepted", accepted, "available", get(chest, "items")));
    }
    if (num(row, "x") != 94) {
      J other = clone(row);
      set(other, "x", N(94));
      J target = get(inside, canonical(other));
      if (target)
        set(obs, "boundaries", O("interior", target, "edge", points));
    }
    KEY(k, obs) {
      T state = criterion(k, p, get(obs, k));
      int n = json_integer_value(get(counts, k));
      set(states, k, S_(status(verdict(L(n ? get(states, k) : S_(pass), S_(state))))));
      set(counts, k, N(n + 1));
    }
  }
  J wire = wire_grade(data("inventory.evidence.json"), false);
  KEY(k, get(wire, "criteria"))
  if (get(states, k) && eq(s(states, k), open_state)) set(states, k, get(get(wire, "criteria"), k));
  if (!result)
    result = verdict(states);
  return O("scope", S_("b1.7.3 chest experiments only"), "criteria", states, "lockstep", counts, "wire",
           wire);
}
