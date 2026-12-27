/* Pairwise cover uses the first maximum in axis insertion order. */
static J pairs(J row) {
  J out = A(), ks = keys(row);
  EACH(a, ks) EACH(b, ks) if (ai < bi) add(out, L(a, get(row, text(a)), b, get(row, text(b))));
  return out;
}
static J plans(J dims, bool full) {
  J rows = L(D());
  KEY(k, dims) {
    J next = A(), values = array(get(dims, k));
    need(len(values) > 0 && len(rows) <= 100000 / len(values), "invalid axis size");
    EACH(r, rows) EACH(v, values) {
      J row = clone(r);
      set(row, k, v);
      add(next, row);
    }
    rows = next;
  }
  if (full || size(dims) < 2)
    return rows;
  J missing = D(), cover = A(), chosen = A();
  EACH(row, rows) {
    J a = A();
    EACH(pair, pairs(row)) {
      T key = canonical(pair);
      set(missing, key, B(1));
      add(a, S_(key));
    }
    add(cover, a);
  }
  while (size(missing)) {
    int most = 0, best = -1;
    EACH(a, cover) {
      int n = 0;
      EACH(k, a) if (get(missing, text(k))) n++;
      if (n > most) {
        most = n;
        best = (int)ai;
      }
    }
    need(best >= 0, "incomplete cover");
    add(chosen, item(rows, best));
    EACH(k, item(cover, best)) json_object_del(missing, text(k));
  }
  return chosen;
}
static J select_rows(bool full, int sample, I seed) {
  J rows = plans(axes, full);
  EACH(r, get(chest, "regressions")) unique(rows, r);
  if (!sample)
    return rows;
  J pool = A();
  EACH(r, plans(axes, true)) if (indexof(rows, r) < 0) add(pool, r);
  need(sample >= 0 && sample <= len(pool), "invalid sample count");
  J picks = words(capture(L(S_(binary("questions")), S_("sample"), S_(fmt("%d", len(pool))),
                            S_(fmt("%d", sample)), S_(fmt("%lld", seed)))));
  need(len(picks) == sample, "incomplete sample");
  EACH(i, picks) {
    J r = item(pool, integer(text(i)));
    need(indexof(rows, r) < 0, "duplicate sample");
    add(rows, r);
  }
  return rows;
}
static J selection(void) {
  return select_rows(flag("all") != NULL, count("sample", 0), integer(opt("seed", "0")));
}
static T script(J r) {
  need(size(r) == size(axes), "invalid axes");
  KEY(k, axes) need(indexof(get(axes, k), field(r, k)) >= 0, k);
  T actor = s(r, "interaction"), reader = eq(actor, "drop-link") ? "1" : "0",
    actors = eq(actor, "contend") ? "0..1" : "0";
  J active = L(S_(actor), field(r, "storage"));
  if (eq(reader, "0"))
    add(active, S_("connected"));
  J out = L(S_(readfile(path(here, "chest.script"))),
            S_(fmt("ticks %lld\ndigest-every 19\n", num(chest, "ticks"))));
  J subs = O("{actors}", S_(actors), "{reader}", S_(reader), "{visitors}",
             S_(eq(actor, "contend") ? actors : reader), "{player_x}", S_(fmt("%lld", num(r, "x") - 1)),
             "{offset}", S_(fmt("%lld", num(r, "x") - 60)));
  EACH(a, get(chest, "actions")) {
    bool use = true;
    for (int i = 2; i < len(a); i++)
      if (!has(active, strAt(a, i)))
        use = false;
    if (!use)
      continue;
    J tick = item(a, 0);
    if (json_is_string(tick))
      tick = field(r, text(tick));
    T line = strAt(a, 1);
    KEY(k, subs) if (strstr(line, k)) line = replace(line, k, s(subs, k));
    add(out, S_(fmt("@ %lld %s\n", number(tick), line)));
  }
  return join(out, "");
}
static T script_key(J r) { return hash(script(r)); }
static bool quantity(J n) { return json_is_integer(n) && number(n) >= 0 && number(n) <= UINT32_MAX; }
static bool known(J x) {
  if (json_is_array(x)) {
    EACH(v, x) if (!known(v)) return false;
    return len(x) > 0;
  }
  if (json_is_object(x)) {
    KEY(k, x) if (!known(get(x, k))) return false;
    return size(x) > 0;
  }
  return x && !json_is_null(x) && !eq(json_string_value(x), "");
}
static J assign(J p) {
  J rules = A(), valid = D(), caps = array(field(p, "capabilities"));
  KEY(k, catalog) {
    bool on = false;
    EACH(c, field(get(catalog, k), "on")) {
      set(valid, text(c), B(1));
      if (has(caps, text(c)))
        on = true;
    }
    if (on)
      add(rules, S_(k));
  }
  EACH(c, caps) need(get(valid, text(c)), "unknown capability");
  STRS(k, "material", "invariant") if (get(p, k)) need(!blank(s(p, k)), fmt("empty %s", k));
  STRS(k, "created", "consumed", "delay", "budget")
  if (get(p, k)) need(quantity(get(p, k)), fmt("invalid %s", k));
  return rules;
}
static J plan(void) {
  J rows = selection(), mods = flag("mods"), variants = L(A()), seen = D();
  if (mods) {
    need(!same(at(mods, 0), at(mods, 1)) && !has(mods, ""), "choose two distinct mods");
    EACH(m, mods) add(variants, L(m));
    add(variants, mods);
  }
  EACH(r, rows) EACH(pair, pairs(r)) set(seen, canonical(pair), B(1));
  J o = O("moment", field(chest, "moment"), "game", field(chest, "game"), "mode", S_("plan only"), "variants",
          variants, "trials", N(len(rows) * len(variants)), "pairs", N(size(seen)), "axes", axes, "cases",
          rows, "actions", field(chest, "actions"), "ticks", field(chest, "ticks"));
  J rules = assign(field(profiles, "chest"));
  if (mods)
    add(rules, S_("compatibility"));
  set(o, "obligations", rules);
  return o;
}
static J tsv(T f, T fields) {
  J ls = lines(f), header = split(strAt(ls, 0), "\t"), out = A();
  EACH(x, words(fields)) need(has(header, text(x)), "wrong headers");
  EACH(line, ls) if (linei && !blank(text(line))) {
    J row = D(), cols = split(text(line), "\t");
    EACH(k, header) if (at(cols, ki)) set(row, text(k), at(cols, ki));
    add(out, row);
  }
  return out;
}
static J discover(void) {
  T dir = strAt(args, 0);
  J contracts = flag("contracts") ? optional("contracts") : D(), found = D(), machines = D();
  bool complete = true;
  EACH(row, tsv(path(dir, "block-entities.tsv"), "class inventory")) {
    T k = s(row, "class"), v = s(row, "inventory");
    need(*k && (eq(v, "true") || eq(v, "false")) && (!get(found, k) || eq(v, s(found, k))),
         "ambiguous block entity");
    set(found, k, S_(v));
  }
  EACH(r, tsv(path(dir, "blocks.tsv"), "id meta mod key block_entity_class")) {
    STRS(k, "id", "meta", "mod", "key") need(*s(r, k), "incomplete block");
    T kind = s(r, "block_entity_class");
    if (!*kind || eq(kind, "-"))
      continue;
    T key = fmt("%s:%s:%s", s(r, "mod"), s(r, "id"), s(r, "meta"));
    need(!get(machines, key), "duplicate block");
    J seen = L(S_("placed"));
    if (!eq(s(r, "mod"), "game"))
      add(seen, S_("mod"));
    if (eq(json_string_value(get(found, kind)), "true"))
      add(seen, S_("inventory"));
    J declared = get(contracts, key) ? get(contracts, key) : D(), all = clone(seen);
    if (get(declared, "capabilities"))
      EACH(c, array(get(declared, "capabilities"))) unique(all, c);
    J p = clone(declared);
    set(p, "capabilities", sorted(all));
    bool unknown = !get(found, kind);
    if (unknown)
      complete = false;
    set(machines, key,
        O("name", field(r, "key"), "observed", seen, "declared", declared, "profile", p, "criteria",
          assign(p), "unknown_entity", B(unknown)));
  }
  KEY(k, contracts) need(get(machines, k), "contract without machine");
  result = complete && size(machines) ? 0 : 2;
  return machines;
}
/* Link the actual chamber contract. No copy of its count or balance rules. */
int chamber_main(int argc, char **argv);
static T balance(J counts) {
  char *argv[9] = {"chamber"};
  if (len(counts) != 7)
    return open_state;
  EACH(n, counts) {
    if (!quantity(n))
      return open_state;
    argv[ni + 1] = fmt("%lld", number(n));
  }
  return status(chamber_main(8, argv));
}
static T criterion(T k, J p, J row) {
  if (!json_is_object(row))
    return open_state;
  J a = A();
  EACH(key, field(field(catalog, k), "observe")) {
    J x = get(row, text(key));
    if (!known(x))
      return open_state;
    add(a, x);
  }
  J first = item(a, 0);
  bool ok = true;
  if (eq(k, "conservation")) {
    if (!get(p, "material") || !same(get(p, "material"), get(row, "material")))
      return open_state;
    J counts = L(first);
    STRS(d, "created", "consumed") add(counts, get(p, d) ? get(p, d) : N(0));
    EACH(x, a) if (xi) add(counts, x);
    return balance(counts);
  } else if (eq(k, "temporality")) {
    if (!quantity(get(p, "delay")))
      return open_state;
    EACH(x, a) if (!quantity(x)) return open_state;
    ok = number(at(a, 1)) - number(first) == num(p, "delay") && number(at(a, 2)) == 1;
  } else if (eq(k, "stability") || eq(k, "concurrency")) {
    bool limit = eq(k, "stability");
    J bound = limit ? get(p, "budget") : at(a, 1);
    if (len(first) < (limit ? 3 : 2) || !quantity(bound))
      return open_state;
    I total = 0;
    EACH(n, first) {
      if (!quantity(n))
        return open_state;
      I v = number(n);
      total = limit ? (total > v ? total : v) : total + v;
    }
    ok = total <= number(bound);
  } else {
    if (eq(k, "determinism")) {
      if (len(first) < 2)
        return open_state;
      a = first;
    }
    if (eq(k, "persistence")) {
      T op = json_string_value(at(a, len(a) - 1));
      if (!eq(op, "reload") && !eq(op, "chunk-reload") && !eq(op, "restart"))
        return open_state;
      json_array_remove(a, len(a) - 1);
    }
    if (eq(k, "compatibility") && (!get(p, "invariant") || !same(get(p, "invariant"), get(row, "invariant"))))
      return open_state;
    EACH(v, a) if (!eq(canonical(v), canonical(at(a, 0)))) ok = false;
  }
  return ok ? pass : fail;
}
static J assess(J p, J observations) {
  J rules = assign(p), out = D();
  need(json_is_object(observations), "expected observations");
  KEY(k, observations) need(has(rules, k), "unexpected observations");
  EACH(k, rules) set(out, text(k), S_(criterion(text(k), p, get(observations, text(k)))));
  return out;
}
static J assessment(void) {
  T name = strAt(args, 0);
  J p = get(profiles, name);
  if (!p)
    p = load(name);
  if (flag("machine")) {
    J m = field(p, opt("machine", ""));
    need(json_is_false(get(m, "unknown_entity")), "unknown entity");
    p = field(m, "profile");
  }
  J states = assess(p, load(strAt(args, 1)));
  result = verdict(states);
  return O("scope", S_("supplied observations"), "criteria", states);
}
