/* Typed transfers between mods. Match on the exact material, then cover the
 * axes per route. An identical empty receiver on two peers proves no progress. */
static void route_ports(J ports, T direction) {
  J seen = D();
  need(len(ports) && len(ports) <= 128, "expected 1..128 route endpoints");
  EACH(p, ports) {
    only_keys(p, eq(direction, "offers") ? "id mod offers" : "id mod accepts policy");
    T id = token(s(p, "id"));
    token(s(p, "mod"));
    need(!get(seen, id), "duplicate endpoint");
    set(seen, id, B(1));
    J items = field(p, direction);
    need(len(items) && len(items) <= 128, "need offered or accepted materials");
    EACH(v, items) need(*text(v) && indexof(items, v) == (int)vi, "duplicate or empty material");
    if (eq(direction, "accepts"))
      need(has(words("deliver reject reference"), s(p, "policy")), "invalid delivery policy");
  }
}
static J route_plan(J spec, bool all) {
  only_keys(spec, "schema game variant seed quantity deadline guest sources sinks axes");
  need(num(spec, "schema") == 1 && eq(s(spec, "game"), "b1.7.3"), "invalid route manifest");
  token(s(spec, "variant"));
  (void)num(spec, "seed");
  need(quantity(get(spec, "quantity")) && num(spec, "quantity") > 0 && quantity(get(spec, "deadline")) &&
           num(spec, "deadline") > 0 && json_is_boolean(get(spec, "guest")),
       "invalid transfer contract");
  J sources = field(spec, "sources"), sinks = field(spec, "sinks"), rows = A();
  route_ports(sources, "offers");
  route_ports(sinks, "accepts");
  J choices = variants(field(spec, "axes"), all);
  EACH(a, sources) EACH(b, sinks) EACH(m, field(a, "offers")) {
    if (!has(get(b, "accepts"), text(m)) || eq(s(a, "mod"), s(b, "mod")))
      continue;
    EACH(v, choices) {
      need(len(rows) < 4096, "more than 4096 route cases");
      add(rows,
          O("from", get(a, "id"), "to", get(b, "id"), "material", m, "axes", v, "policy", get(b, "policy")));
    }
  }
  need(len(rows) > 0, "no cross-mod transfer with a shared material");
  return O("plan", S_(fingerprint(L(spec, rows))), "contract", spec, "cases", rows);
}
static J route_template(J plan) {
  J rows = A();
  EACH(r, field(plan, "cases")) {
    J v = O("ready", Z, "sent", Z, "ticks", Z, "stored", Z, "other_slot", Z, "in_transit", Z, "ground", Z,
            "first", Z);
    if (truth(get(get(plan, "contract"), "guest"))) {
      set(v, "server_revision", Z);
      set(v, "guest_revision", Z);
      set(v, "guest_stored", Z);
    }
    add(rows, O("case", r, "observation", v));
  }
  return O("plan", field(plan, "plan"), "inputs", Z, "cases", rows);
}
static J route_index(J plan, J samples) {
  J index = D();
  EACH(r, field(plan, "cases")) set(index, fingerprint(r), Z);
  if (!samples)
    return index;
  need(same(get(samples, "plan"), get(plan, "plan")), "observations from another plan");
  EACH(row, array(field(samples, "cases"))) {
    T key = fingerprint(field(row, "case"));
    J v = field(row, "observation");
    need(get(index, key) == Z && json_is_object(v), "unknown or repeated route");
    set(index, key, v);
  }
  return index;
}
static bool route_window(J p, J v) {
  if (!truth(get(v, "ready")) || !same(get(v, "sent"), get(p, "quantity")) ||
      !same(get(v, "ticks"), get(p, "deadline")))
    return false;
  STRS(k, "stored", "other_slot", "in_transit", "ground", "first") if (!quantity(get(v, k))) return false;
  return num(v, "first") <= num(p, "deadline") && (!num(v, "stored") || num(v, "first") > 0);
}
static T route_balance(J p, J v) {
  return balance(L(get(p, "quantity"), N(0), N(0), get(v, "stored"), get(v, "other_slot"),
                   get(v, "in_transit"), get(v, "ground")));
}
static bool same_route_end(J a, J b) {
  STRS(k, "stored", "other_slot", "in_transit", "ground") if (!same(get(a, k), get(b, k))) return false;
  return true;
}
static J route_check(J p, T policy, J v, J ref, bool comparing) {
  if (!route_window(p, v))
    return O("window", S_(open_state));
  J checks = O("conservation", S_(route_balance(p, v)));
  if (eq(policy, "deliver"))
    set(checks, "delivery", S_(same(get(v, "stored"), get(p, "quantity")) ? pass : fail));
  if (eq(policy, "reject"))
    set(checks, "rejection",
        S_(!num(v, "first") && !num(v, "stored") && !num(v, "other_slot") ? pass : fail));
  if (comparing || eq(policy, "reference")) {
    bool usable = route_window(p, ref) && eq(route_balance(p, ref), pass) && !num(ref, "in_transit");
    set(checks, "reference", S_(!usable ? open_state : same_route_end(v, ref) ? pass : fail));
  }
  if (truth(get(p, "guest"))) {
    J a = get(v, "server_revision"), b = get(v, "guest_revision"), c = get(v, "guest_stored");
    set(checks, "synchronization",
        S_(!revision(a) || !revision(b) || !same(a, b) || !quantity(c) ? open_state
           : same(c, get(v, "stored"))                                 ? pass
                                                                       : fail));
  }
  return checks;
}
static J route_report(J plan, J samples, J reference) {
  J current = route_index(plan, samples), prior = route_index(plan, reference), rows = A(), states = A();
  J counts = O(pass, N(0), fail, N(0), open_state, N(0)), p = field(plan, "contract");
  J input = get(samples, "inputs");
  bool identified = json_is_string(input) && *text(input);
  bool comparable = identified && reference && same(input, get(reference, "inputs")) &&
                    same(either(get(samples, "registry"), Z), either(get(reference, "registry"), Z));
  EACH(r, field(plan, "cases")) {
    T id = fingerprint(r);
    J v = get(current, id);
    J checks = route_check(p, s(r, "policy"), v, comparable ? get(prior, id) : NULL, reference != NULL);
    if (!identified || (reference && !comparable))
      set(checks, "inputs", S_(open_state));
    T state = status(verdict(checks));
    increment(counts, state);
    add(states, S_(state));
    T outcome = !route_window(p, v)                              ? open_state
                : !eq(route_balance(p, v), pass)                 ? "imbalance"
                : same(get(v, "stored"), get(p, "quantity"))     ? "delivered"
                : same(get(v, "other_slot"), get(p, "quantity")) ? "other-slot"
                : same(get(v, "ground"), get(p, "quantity"))     ? "on-ground"
                : same(get(v, "in_transit"), get(p, "quantity")) ? "in-transit"
                                                                 : "mixed";
    add(rows, O("case", r, "checks", checks, "observation", v, "outcome", S_(outcome), "verdict", S_(state)));
  }
  return O("scope", S_("supplied route observations"), "plan", field(plan, "plan"), "inputs",
           either(input, Z), "counts", counts, "cases", rows, "verdict", S_(status(verdict(states))));
}
/* The JVM driver has a fixed physical layout. Bind its measurements to that
 * exact plan so editing a JSON axis cannot relabel an existing experiment. */
static void mango_plan(J plan) {
  need(eq(s(plan, "plan"), "0a544e85f49d5061c469a4a270123cdfe081a67bed9455dee4ba4aca23e6336c"),
       "live driver requires reviewed Mango Volume 3 plan");
}
static I route_clock(J trace, int row, T expected) {
  J record = words(strAt(trace, row));
  need(len(record) == 4 && eq(join(L(at(record, 0), at(record, 1), at(record, 2)), " "), expected),
       "unexpected world clock");
  I tick = integer(strAt(record, 3));
  need(tick >= 0, "world clock went backwards");
  return tick;
}
static J route_trace(J plan, J trace, T inputs) {
  mango_plan(plan);
  J sample = route_template(plan);
  set(sample, "inputs", S_(inputs));
  need(len(trace) == 17 && eq(strAt(trace, 16), "ROUTE done"), "incomplete transfer trace");
  J start = words(strAt(trace, 0));
  need(len(start) == 7 && prefix(strAt(trace, 0), "ROUTE start 777777 -56 25 "), "wrong pack start");
  I pipe = integer(strAt(start, 5)), machine = integer(strAt(start, 6));
  need(pipe > 0 && pipe < 256 && machine > 0 && machine < 256 && pipe != machine,
       "unexpected block registry");
  set(sample, "registry", O("pipe", N(pipe), "machine", N(machine)));
  I setup = route_clock(trace, 1, "ROUTE clock 4"), injection = route_clock(trace, 2, "ROUTE clock 20");
  I completed = route_clock(trace, 3, "ROUTE clock 260");
  need(setup < injection && completed - injection == 240, "world did not advance for 240 ticks");
  EACH(row, field(sample, "cases")) {
    J line = words(strAt(trace, 4 + rowi)), r = field(row, "case"), v = field(row, "observation");
    need(len(line) == 10 && eq(strAt(line, 0), "ROUTE") && eq(strAt(line, 1), "row") &&
             eq(strAt(line, 2), s(r, "to")) && eq(strAt(line, 3), s(field(r, "axes"), "face")),
         "wrong route identity");
    int i = 4;
    STRS(key, "sent", "stored", "other_slot", "in_transit", "ground", "first") {
      J n = N(integer(strAt(line, i++)));
      need(quantity(n), "invalid transfer count");
      set(v, key, n);
    }
    set(v, "ticks", N(completed - injection));
    set(v, "ready", B(1));
  }
  return sample;
}
static J mango_live(J plan, T dir) {
  mango_plan(plan);
  need(dir && !mkdir(dir, 0700), "--live requires --out NEW_DIRECTORY");
  need(!run(L(S_("bash"), S_(path(here, "routes/run.sh")), S_(dir)), NULL, NULL, "/dev/stderr", NULL),
       "Mango capture failed, inspect local logs");
  T inputs = filehash(path(dir, "inputs.sha256"));
  J runs = D();
  STRS(id, "solo1", "solo2", "host1", "host2") {
    J sample = route_trace(plan, lines(path(dir, fmt("%s.obs", id))), inputs);
    publish(path(dir, fmt("%s.json", id)), sample);
    set(runs, id, sample);
  }
  J ref = get(runs, "solo1"), current = get(runs, "host1");
  bool stable = same(ref, get(runs, "solo2")) && same(current, get(runs, "host2"));
  bool registry = same(get(ref, "registry"), get(current, "registry"));
  J report_ = stable && registry
                  ? route_report(plan, current, ref)
                  : O("plan", field(plan, "plan"), "inputs", S_(inputs), "verdict", S_(open_state));
  set(report_, "stable", B(stable));
  set(report_, "same_registry", B(registry));
  set(report_, "scope", S_("Mango Volume 3 on Lazuria, host vs solo at 240 ticks, no guest"));
  publish(path(dir, "report.json"), report_);
  return report_;
}
/* Replay both sides from the actual rows. A precomputed report cannot certify itself. */
static T matrix_inputs(J control, J candidate) {
  J common = A();
  T added = NULL, jar = "  pack/mods/worldline-candidate.jar";
  EACH(line, candidate) {
    T value = text(line);
    need(strlen(value) > 66 && hexadecimal(slice(value, 64)), "missing route input hash");
    if (eq(value + 64, jar)) {
      need(!added, "duplicate route candidate");
      added = slice(value, 64);
    } else
      add(common, line);
  }
  need(added && len(common) && same(control, common), "expected only the candidate JAR to change");
  return added;
}
static J route_matrix(J plan, T dir) {
  mango_plan(plan);
  J base = lines(path(dir,"control/inputs.sha256"));
  T change = matrix_inputs(base, lines(path(dir,"candidate/inputs.sha256")));
  T inputs = fingerprint(base);
  J runs = D(), comparisons = D();
  bool repeatable = true, registry = true, timing = true, failed = false, missing = false;
  STRS(arm, "control", "candidate") STRS(mode, "solo", "host") {
    T key = fmt("%s/%s", arm, mode);
    J a = route_trace(plan,lines(path(dir,fmt("%s1.obs",key))),inputs);
    J b = route_trace(plan,lines(path(dir,fmt("%s2.obs",key))),inputs);
    if (!same(a,b)) repeatable = false;
    set(runs,key,a);
  }
  STRS(edge,"control/solo control/host","candidate/solo candidate/host",
       "control/solo candidate/solo","control/host candidate/host") {
    J pair = words(edge), ref = field(runs,strAt(pair,0)), actual = field(runs,strAt(pair,1));
    if (!same(field(ref,"registry"),field(actual,"registry"))) registry = false;
    J report_ = route_report(plan,actual,ref);
    if (eq(s(report_,"verdict"),fail)) failed = true;
    if (eq(s(report_,"verdict"),open_state)) missing = true;
    J changes = A();
    EACH(row,field(actual,"cases")) {
      J prior = field(item(field(ref,"cases"),(int)rowi),"observation");
      if (num(prior,"first")!=num(field(row,"observation"),"first"))
        add(changes,field(row,"case"));
    }
    if (len(changes)) timing = false;
    set(report_,"arrival_changes",changes);
    set(comparisons,edge,report_);
  }
  result = !registry || !repeatable ? 2 : failed ? 1 : missing || !timing ? 2 : 0;
  return O("scope",S_("supplied Mango solo and host observations, no guest"),"inputs",S_(inputs),
           "candidate_sha256",S_(change),"stable",B(repeatable),"registry",B(registry),
           "arrival_equal",B(timing),"comparisons",comparisons,"verdict",S_(status(result)));
}
static J routes_command(void) {
  T manifest = strAt(args, 0);
  J plan = route_plan(eq(manifest, "mango") ? data("routes/mango.json") : load(manifest), flag("all"));
  need(!flag("reference") || flag("observations"), "reference requires observations");
  if (flag("matrix")) {
    need(eq(manifest,"mango") && !flag("all"), "matrix requires routes mango");
    return route_matrix(plan,opt("matrix",NULL));
  }
  if (flag("template"))
    return route_template(plan);
  if (!flag("observations") && !flag("live"))
    return plan;
  need(!flag("live") || (eq(manifest, "mango") && !flag("all")), "live requires routes mango");
  J report_ = flag("live") ? mango_live(plan, opt("out", NULL))
                           : route_report(plan, optional("observations"), optional("reference"));
  result = eq(s(report_, "verdict"), pass) ? 0 : eq(s(report_, "verdict"), fail) ? 1 : 2;
  return report_;
}
