/* Plan explicit edges before classifying any supplied observations. */
static bool subset(J a, J b) {
  EACH(v, a) if (!has(b, text(v))) return false;
  return true;
}
static J minus(J a, J b) {
  J out = A();
  EACH(v, a) if (!has(b, text(v))) add(out, v);
  return out;
}
static void only_keys(J o, T allowed) {
  need(json_is_object(o) && subset(keys(o), words(allowed)), "unexpected keys");
}
static J node_map(J items, J defaults, bool infer) {
  need(len(items) >= 2, "need at least two capsules");
  J nodes = D();
  EACH(v, items) {
    T name;
    J ports_;
    if (json_is_string(v)) {
      name = token(text(v));
      ports_ = get(defaults, name);
      if (!ports_ && infer)
        ports_ = O("reads", A(), "writes", A());
      need(ports_, fmt("missing %s", name));
    } else {
      name = token(s(v, "name"));
      ports_ = v;
      need(size(v) == 3 && !get(defaults, name), "invalid or reserved contract");
    }
    need(!get(nodes, name), "duplicate capsule");
    set(nodes, name, O("reads", names(field(ports_, "reads")), "writes", names(field(ports_, "writes"))));
  }
  return nodes;
}
static J variants(J dims, bool full) {
  need(json_is_object(dims) && size(dims) <= 12, "too many axes");
  J sorted_dims = D();
  int n = 1;
  EACH(key, sorted(keys(dims))) {
    T k = token(text(key));
    J a = get(dims, k);
    need(len(a) && len(a) <= 4096 / n, "invalid axes");
    EACH(x, a)
    need(indexof(a, x) == (int)xi && (json_is_integer(x) || (json_is_string(x) && *text(x))), "invalid axes");
    set(sorted_dims, k, a);
    n *= len(a);
  }
  return plans(sorted_dims, full);
}
typedef struct {
  J tasks, used, adapters, groups, facts, rules;
} graph;
static void connect_nodes(graph g, T k, T kind_, T a, T b) {
  J adapter = Z;
  if (!get(get(g.facts, "resources"), k)) {
    EACH(v, g.adapters) {
      J group_ = field(g.groups, text(v));
      if (has(group_, a) && has(group_, b))
        adapter = v;
    }
  }
  set(g.used, a, B(1));
  set(g.used, b, B(1));
  set(g.tasks, fmt("%s:%s:%s>%s", k, kind_, a, b),
      O("resource", S_(k), "kind", S_(kind_), "order", L(S_(a), S_(b)), "adapter", adapter, "criteria",
        either(get(g.rules, k), A())));
}
static bool handoff(J t) { return eq(s(t, "kind"), "handoff"); }
static J build_graph(J d, bool full) {
  only_keys(d, "schema game variant capsules inputs contracts axes discover");
  need(num(d, "schema") == 1 && eq(s(d, "game"), "b1.7.3") && !!get(d, "discover") != !!get(d, "capsules"),
       "invalid graph");
  T variant = token(s(d, "variant"));
  J defaults = data("graphs/contracts.json"), nodes;
  graph g = {D(),  D(),
             A(),  O("chest", words("slots transfer"), "terrain", words("climate ground caves land terrain")),
             NULL, D()};
  if (get(d, "discover")) {
    T base = path(root, "capsules");
    J selected = names(get(d, "discover"));
    if (!len(selected)) {
      EACH(v, children(base)) {
        T dir = path(base, text(v));
        if (regular(path(dir, "capsule.h")) || regular(fmt("%s/%s.c", dir, text(v))))
          add(selected, v);
      }
    }
    nodes = node_map(selected, defaults, true);
    g.facts = inspect(base, selected);
    J resources = get(g.facts, "resources");
    KEY(k, resources)
    EACH(p, get(resources, k)) unique(field(field(nodes, s(p, "capsule")), s(p, "access")), S_(token(k)));
  } else
    nodes = node_map(field(d, "capsules"), defaults, false);
  J inputs = names(either(get(d, "inputs"), A())), contracts = either(get(d, "contracts"), D()),
    ruleset = D();
  need(json_is_object(contracts), "invalid contracts");
  KEY(k, contracts) {
    J p = get(contracts, k);
    only_keys(p, "capabilities material created consumed delay budget invariant");
    J r = assign(p);
    need(len(r), "empty contract");
    set(g.rules, token(k), r);
    EACH(x, r) set(ruleset, text(x), field(catalog, text(x)));
  }
  J producers = D(), readers = D();
  EACH(name, sorted(keys(nodes))) {
    T n = text(name);
    STRS(op, "reads", "writes") {
      EACH(v, field(get(nodes, n), op)) push(eq(op, "reads") ? readers : producers, text(v), name);
    }
  }
  J missing = sorted(minus(minus(keys(readers), keys(producers)), inputs));
  need(subset(inputs, keys(readers)), "unused external input");
  if (eq(variant, "vanilla")) {
    KEY(k, g.groups) if (subset(get(g.groups, k), keys(nodes))) add(g.adapters, S_(k));
  }
  EACH(v, sorted(keys(producers))) {
    T k = text(v);
    J writers = get(producers, k);
    EACH(a, writers)
    EACH(b, get(readers, k)) if (!same(a, b)) connect_nodes(g, k, "handoff", text(a), text(b));
    EACH(a, writers) EACH(b, writers) if (ai < bi) {
      connect_nodes(g, k, "writes", text(a), text(b));
      connect_nodes(g, k, "writes", text(b), text(a));
    }
  }
  J external = A(), incoming = D(), touched = D();
  KEY(k, g.tasks) {
    J t = get(g.tasks, k);
    set(touched, s(t, "resource"), B(1));
    if (get(t, "adapter") != Z && !len(get(t, "criteria")))
      continue;
    add(external, S_(k));
    if (handoff(t))
      push(incoming, strAt(get(t, "order"), 1), S_(k));
  }
  need(subset(keys(contracts), keys(touched)), "contract without interaction");
  EACH(v, external) {
    J t = get(g.tasks, text(v));
    if (!handoff(t))
      continue;
    J parents = A();
    EACH(parent, get(incoming, strAt(get(t, "order"), 0)))
    if (!same(get(get(g.tasks, text(parent)), "resource"), get(t, "resource"))) add(parents, parent);
    set(t, "parents", parents);
  }
  J dims = either(get(d, "axes"), D());
  need(!size(dims) || len(external), "axes require external observations");
  J out =
      O("schema", N(1), "game", field(d, "game"), "variant", S_(variant), "capsules", nodes, "inputs", inputs,
        "catalog", ruleset, "contracts", contracts, "interactions", g.tasks, "adapters", g.adapters,
        "external", external, "missing_inputs", missing, "isolated", sorted(minus(keys(nodes), keys(g.used))),
        "cases", len(external) ? variants(dims, full) : A(), "full", B(full));
  if (g.facts)
    set(out, "discovery", g.facts);
  set(out, "key", S_(fingerprint(out)));
  return out;
}
static J blank_point(J task) {
  J p = D(), criteria = D();
  if (handoff(task)) {
    STRS(k, "sent", "received") set(p, k, O("revision", Z, "value", Z));
    J parents = D();
    EACH(k, get(task, "parents")) set(parents, text(k), Z);
    set(p, "parents", parents);
  } else {
    EACH(k, get(task, "order")) push(p, "writes", O("by", k, "read", Z, "commit", Z));
  }
  EACH(v, get(task, "criteria")) {
    T k = text(v);
    J row = D();
    EACH(f, field(field(catalog, k), "observe")) set(row, text(f), Z);
    if (eq(k, "conservation"))
      set(row, "material", Z);
    if (eq(k, "compatibility"))
      set(row, "invariant", Z);
    set(criteria, k, row);
  }
  set(p, "criteria", criteria);
  return p;
}
static J template_(J plan_) {
  J ext = get(plan_, "external"), cases = A();
  need(len(ext), "no external observations");
  EACH(row, get(plan_, "cases")) {
    J points = D();
    EACH(k, ext) set(points, text(k), blank_point(field(get(plan_, "interactions"), text(k))));
    add(cases, O("axes", row, "observations", points));
  }
  return O("plan", field(plan_, "key"), "cases", cases);
}
static bool revision(J x) { return json_is_integer(x) && number(x) >= 0; }
static T delivery(J p) {
  STRS(k, "sent", "received") {
    J v = get(p, k);
    if (!revision(get(v, "revision")) || !known(get(v, "value")))
      return open_state;
  }
  return eq(canonical(get(p, "sent")), canonical(get(p, "received"))) ? pass : fail;
}
static T serial(J t, J p) {
  J writes = get(p, "writes");
  if (len(writes) != 2)
    return open_state;
  EACH(w, writes)
  if (!revision(get(w, "read")) || !revision(get(w, "commit")) ||
      !same(get(w, "by"), at(get(t, "order"), wi))) return open_state;
  EACH(w, writes) if (num(w, "commit") <= num(w, "read")) return fail;
  return num(at(writes, 0), "commit") == num(at(writes, 1), "read") ? pass : fail;
}
static J observe_point(J task, J profile, J p, J points) {
  if (!json_is_object(p))
    return O("observation", S_(open_state));
  J states = D();
  if (handoff(task)) {
    set(states, "handoff", S_(delivery(p)));
    J parents = either(get(p, "parents"), D());
    need(json_is_object(parents) && subset(keys(parents), get(task, "parents")), "unexpected input revision");
    EACH(x, get(task, "parents")) {
      T k = text(x);
      J used = get(parents, k), expected = get(get(get(points, k), "received"), "revision");
      set(states, fmt("input revision %s", k),
          S_(!revision(used) || !revision(expected) ? open_state
             : same(used, expected)                 ? pass
                                                    : fail));
    }
  } else
    set(states, "write order", S_(serial(task, p)));
  J criteria = either(get(p, "criteria"), D());
  if (profile)
    json_object_update(states, assess(profile, criteria));
  else
    need(json_is_object(criteria) && !size(criteria), "unexpected criteria");
  return states;
}
static J audit(J plan_, J supplied) {
  J samples = D(), external = get(plan_, "external"), cases = get(plan_, "cases"), out = D();
  EACH(r, cases) set(samples, fingerprint(r), Z);
  if (supplied) {
    need(eq(s(supplied, "plan"), s(plan_, "key")), "wrong plan");
    EACH(r, array(field(supplied, "cases"))) {
      T id = fingerprint(field(r, "axes"));
      J points = field(r, "observations");
      need(json_is_object(points) && get(samples, id) == Z && subset(keys(points), external),
           "unknown or duplicate observation");
      set(samples, id, points);
    }
  }
  EACH(x, external) {
    T k = text(x);
    J t = field(get(plan_, "interactions"), k), p = get(get(plan_, "contracts"), s(t, "resource"));
    J counts = O(pass, N(0), fail, N(0), open_state, N(0)), first = D(), states = A();
    EACH(row, cases) {
      J points = get(samples, fingerprint(row)), checks = observe_point(t, p, get(points, k), points);
      T state = status(verdict(checks));
      add(states, S_(state));
      increment(counts, state);
      if (!eq(state, pass) && !get(first, state))
        set(first, state, O("axes", row, "checks", checks));
    }
    set(out, k, O("counts", counts, "first", first, "verdict", S_(status(verdict(states)))));
  }
  return out;
}
static J graph_command(void) {
  bool live = flag("live"), all = flag("all");
  need(!flag("plant") && !flag("calibrate") && !flag("case"),
       "use plain compose for individual cases or fault injection");
  T name = opt("graph", "chest");
  J input = flag("auto") || (flag("suggest") && !flag("graph"))
                ? O("schema", N(1), "game", S_("b1.7.3"), "variant", S_("vanilla"), "discover",
                    either(flag("auto"), A()))
            : has(words("chest terrain world"), name) ? data(fmt("graphs/%s.json", name))
                                                      : load(name);
  J p = build_graph(input, all), facts = get(p, "discovery"), errors = get(facts, "errors"),
    adapters = get(p, "adapters"), exp = D(), ext = get(p, "external"), tasks = get(p, "interactions");
  bool incomplete = size(errors) > 0;
  if (!flag("plan") && !flag("suggest") && !flag("template")) {
    if (incomplete) {
      result = 2;
      return O("plan", get(p, "key"), "verdict", S_(open_state), "errors", errors);
    }
    need(!live || len(adapters), "no live probe for this selection");
    EACH(v, adapters) {
      T k = text(v);
      J d = eq(k, "chest") ? composition(select_rows(all, 0, 0), "", false, live) : terrain(all, live, false);
      set(d, "verdict", S_(status(result)));
      set(exp, k, d);
    }
    J points = optional("observations"), external = audit(p, points), states = A();
    STRS(g, "a", "b") {
      J group_ = eq(g, "a") ? exp : external;
      KEY(k, group_) add(states, field(get(group_, k), "verdict"));
    }
    if (len(get(p, "missing_inputs")) || len(get(p, "isolated")))
      add(states, S_(open_state));
    result = verdict(states);
    return O("plan", get(p, "key"), "verdict", S_(status(result)), "interactions", N(size(tasks)),
             "missing_inputs", get(p, "missing_inputs"), "isolated", get(p, "isolated"), "experiments", exp,
             "external_source", S_(points ? "supplied observations" : "none"), "external", external);
  }
  need(!live && !flag("observations"), "plan only describes the work");
  if (flag("template")) {
    need(!incomplete, "incomplete C contracts");
    return template_(p);
  }
  if (has(adapters, "chest"))
    set(exp, "chest", O("cases", N(len(select_rows(all, 0, 0))), "checkpoints_per_case", N(7)));
  if (has(adapters, "terrain"))
    set(exp, "terrain", terrain(all, false, true));
  J summary = O("interactions", N(size(tasks)), "external", N(len(ext)), "observations",
                N(len(ext) * len(get(p, "cases"))));
  if (facts) {
    set(summary, "capsules", N(size(get(p, "capsules"))));
    set(summary, "resources", N(size(get(facts, "resources"))));
    set(summary, "shared_arguments", N(len(get(facts, "shared_arguments"))));
    set(summary, "calls", N(len(get(facts, "calls"))));
    set(summary, "incomplete", sorted(keys(errors)));
  }
  result = incomplete ? 2 : 0;
  if (flag("suggest")) {
    need(facts, "suggest needs discovery");
    J rev = review(facts);
    set(rev, "mode", S_("suggestions only"));
    set(rev, "summary", summary);
    set(rev, "plan", get(p, "key"));
    return rev;
  }
  set(p, "mode", S_("plan only"));
  set(p, "summary", summary);
  set(p, "experiments", exp);
  return p;
}
