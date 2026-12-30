/* Differential controls are independent of the candidate and its reference files. */
static void check_case(bool ok, T file, int line) {
  if (!ok) {
    fprintf(stderr, "failed control at %s:%d\n", file, line);
    exit(1);
  }
}
#define expect(x) check_case(!!(x), __FILE__, __LINE__)
#define rejects(...)                                                                                         \
  do {                                                                                                       \
    need(!fflush(NULL), "flush");                                                                            \
    pid_t child_ = fork();                                                                                   \
    need(child_ >= 0, "fork");                                                                               \
    if (!child_) {                                                                                           \
      if (!freopen("/dev/null", "w", stderr))                                                                \
        _exit(3);                                                                                            \
      __VA_ARGS__;                                                                                           \
      _exit(0);                                                                                              \
    }                                                                                                        \
    int status_;                                                                                             \
    expect(waitpid(child_, &status_, 0) == child_ && WIFEXITED(status_) && WEXITSTATUS(status_) == 2);       \
  } while (0)
static void check_peer(void) {
  T host="[host] BoronTrial [/127.0.0.1:1234] logged in with entity id 3\nPEER joined\n"
         "PEER fixture 1 65 2\nFEED pipe 1\nMACHINE top 1\nMACHINE input 1 other 0 moving 0\n"
         "TRANSFER stocked 1 0 0\nTRANSFER taken 0 1 0\n"
         "TRANSFER returned 1 0 0\n[host] conservation moves=4 violations=0 crafts=0 items=10\n"
         "[host] Stopped\n";
  expect(truth(field(peer_endpoint(host,true,false,PEER_PIPE,false),"matched")));
  rejects(peer_endpoint(host,true,false,PEER_CHEST,false));
  T misplaced=fmt("%.*s%s%s",(int)(strstr(host,"MACHINE input")-host),host,
                  "MACHINE input 0 other 1 moving 0\n",strstr(host,"TRANSFER stocked"));
  expect(!truth(field(peer_endpoint(misplaced,true,false,PEER_PIPE,false),"matched")));
  T omitted=fmt("%.*s%s",(int)(strstr(host,"MACHINE top")-host),host,strstr(host,"TRANSFER stocked"));
  rejects(peer_endpoint(omitted,true,false,PEER_PIPE,false));
  T first = "LOGISTICS provider 1 basic 3 request 2\nLOGISTICS unavailable 14 rejected\n"
            "LOGISTICS quiet 40 stock 3 input 0 chest 0 moving 0\nLOGISTICS order 15 machine\n";
  T last = "LOGISTICS order 15 chest\nLOGISTICS delivered path 15 stock 1 input 1 chest 1 moving 0\n"
           "FEED logistics 1\n";
  T receipt = "LOGISTICS delivered path 60 stock 2 input 1 chest 0 moving 0\n";
  T head = fmt("%.*s%s",(int)(strstr(host,"FEED pipe")-host),host,first);
  T tail = fmt("%s%s",last,strstr(host,"TRANSFER stocked"));
  T routed = fmt("%s%s%s",head,receipt,tail);
  expect(truth(field(peer_endpoint(routed,true,false,PEER_LOGISTICS,false),"matched")));
  rejects(peer_endpoint(fmt("%s%s",head,tail),true,false,PEER_LOGISTICS,false));
  T wrong = fmt("%sLOGISTICS delivered path 15 stock 2 input 1 chest 0 moving 0\n%s",head,tail);
  expect(!truth(field(peer_endpoint(wrong,true,false,PEER_LOGISTICS,false),"matched")));
  rejects(peer_endpoint(routed,true,false,PEER_CHEST,false));
  rejects(peer_endpoint(strstr(host,"PEER joined"),true,false,PEER_PIPE,false));
  T body="BORON_READY client\nPEER connected\nPEER opening -1 67 2\n"
         "TRANSFER received 1 0 0\nTRANSFER confirmed 0 1 0\nTRANSFER settled 1 0 0\n";
  expect(truth(field(peer_endpoint(body,false,true,PEER_PIPE,false),"matched")));
  rejects(peer_endpoint(body,false,false,PEER_PIPE,false));
  rejects(peer_endpoint(body,false,true,PEER_PIPE,true));
  rejects(peer_endpoint("PEER connected\nPEER opening 1 2 3\n",false,false,PEER_PIPE,false));
  T bad="PEER connected\nPEER opening 1 2 3\nTRANSFER received 1 0 0\n"
        "TRANSFER confirmed 0 1 0\nTRANSFER settled 1 1 0\n";
  expect(!truth(field(peer_endpoint(bad,false,false,PEER_PIPE,false),"matched")));
}

static void check_stalls(void) {
  J rows=A();
  for (int i=0;i<360;i++)
    add(rows,S_(fmt("STREAM_FRAME %d 10000 %d 800 100 0",i,i==228?99999100:100)));
  add(rows,S_("STREAM_TRIP frames=360 ticks=60 p50=1000 p95=1000 p99=1000 max=100000000"));
  add(rows,S_("LIVESCENE passed"));
  J run=stall_trace(rows,100);
  expect(len(field(run,"events"))==1 && num(run,"worst_frame")==228);
  J spike=item(field(run,"events"),0);
  expect(eq(s(spike,"phase"),"movement") && num(spike,"tick")==38);
  expect(len(field(stall_trace(rows,101),"events"))==0);
  rejects(stall_trace(rows,0));
  J lap=A();
  add(lap,S_("frame_ns callback_ns update_ns allocated allocated_frame gc_ms gc_count heap utc frame simulation_ns chunks"));
  for (int i=0;i<960;i++)
    add(lap,S_(fmt("%d 50 50 0 10 0 0 1 123 %d %d 0",i==162 ? 277000000 : 1000,i,i==162 ? 273000000 : 1)));
  J measured=station_lap(lap,100);
  expect(num(measured,"worst_frame")==162 && len(field(measured,"events"))==1);
  expect(eq(s(item(field(measured,"events"),0),"phase"),"simulation"));
  rejects(json_array_remove(lap,960);station_lap(lap,100));
  rejects(json_array_set(lap,2,at(lap,1));station_lap(lap,100));
  rejects(json_array_remove(rows,359);stall_trace(rows,100));
  rejects(json_array_remove(rows,361);stall_trace(rows,100));
  rejects(json_array_set(rows,1,at(rows,0));stall_trace(rows,100));
  rejects(json_array_set(rows,1,S_("STREAM_FRAME 1 10000 -2 800 100 0"));stall_trace(rows,100));
}
static void check_catalog(void) {
  J p = field(profiles, "electric-furnace-example"), sample = data("furnace.observations.json");
  J faults = O("conservation", L(S_("ground"), N(1)), "persistence", L(S_("restored"), pair(0, 0)),
               "determinism", L(S_("runs"), pair(1, 2)), "symmetry", L(S_("original"), S_("east")),
               "temporality", L(S_("completions"), N(2)), "boundaries", L(S_("edge"), N(1)), "concurrency",
               L(S_("accepted"), pair(2, 1)), "synchronization", L(S_("client"), L(N(0))), "isolation",
               L(S_("neighbor_after"), N(4)), "recovery", L(S_("recovered"), pair(0, 0)), "stability",
               L(S_("samples"), L(N(0), N(33), N(0))), "compatibility", L(S_("ab"), N(2)));
  J clean = assess(p, sample);
  expect(size(clean) == 12 && !verdict(clean) && same(keys(faults), keys(catalog)));
  KEY(k, faults) {
    J broken = json_deep_copy(sample), pair_ = get(faults, k), row = get(broken, k), wanted = clone(clean);
    T key = strAt(pair_, 0);
    set(row, key, at(pair_, 1));
    set(wanted, k, S_(fail));
    expect(same(assess(p, broken), wanted));
    json_object_del(row, key);
    set(wanted, k, S_(open_state));
    expect(same(assess(p, broken), wanted) && verdict(wanted) == 2);
  }
  J bad = O("conservation", L(S_("material"), S_("ore")), "persistence", L(S_("operation"), S_("reopen")),
            "determinism", L(S_("runs"), L(N(3))), "compatibility", L(S_("invariant"), S_("other")),
            "concurrency", L(S_("accepted"), L(N(1))), "stability", L(S_("samples"), L(N(12))), "temporality",
            L(S_("start"), N(-1)));
  KEY(k, bad) {
    J r = clone(get(sample, k));
    set(r, strAt(get(bad, k), 0), at(get(bad, k), 1));
    expect(eq(criterion(k, p, r), open_state));
  }
  rejects(assign(O("capabilities", L(S_("inventry")))));
  rejects(J wrong = clone(p); set(wrong, "delay", B(1)); assign(wrong));
  rejects(assess(get(profiles, "chest"), sample));
  expect(verdict(A()) == 2 && verdict(words("fail unresolved")) == 1);
}
static void check_archive(void) {
  J inputs = O("a", O("s", Z, "x", Z), "b", O("s", Z), "vanilla", O("s", Z, "x", Z)), mods = words("a b");
  expect(!len(get(pairs_available(inputs, mods), "common_inputs")));
  set(inputs, "b+a", O("s", Z));
  expect(same(get(pairs_available(inputs, mods), "common_inputs"), L(S_("s"))));
  rejects(pairs_available(inputs, words("a a")));
  T dir = make_room("machine");
  put_text(path(dir, "block-entities.tsv"), "class\tinventory\nBox\ttrue\nMotor\tfalse\n");
  FILE *f = create(path(dir, "blocks.tsv"));
  fputs("mod\tid\tmeta\tkey\tblock_entity_class\n", f);
  for (int i = 0; i < 30; i++)
    fprintf(f, "example\t42\t%d\tmachine%d\tBox\n", i, i);
  finish(f);
  T contracts = scratch("contracts");
  publish(contracts, O("example:42:0", get(profiles, "electric-furnace-example")));
  J previous = flags, original = args;
  args = L(S_(dir));
  flags = O("contracts", L(S_(contracts)));
  J records = discover();
  expect(!result && size(records) == 30 && len(get(get(records, "example:42:0"), "criteria")) == 12);
  for (int i = 1; i < 30; i++) {
    J a = get(get(records, fmt("example:42:%d", i)), "criteria");
    expect(has(a, "conservation") && has(a, "compatibility") && !has(a, "temporality"));
  }
  rejects(overwrite(path(dir, "block-entities.tsv"), "class\tinventory\nBox\tunknown\n"); discover());
  args = original;
  flags = previous;
}
static void check_evidence(void) {
  J pilot = select_rows(false, 0, 0), full = select_rows(true, 0, 0), map = D(), seen = D();
  expect(len(pilot) == 10 && len(full) == 54 && len(plans(axes, false)) == 9);
  EACH(row, full) {
    set(map, script_key(row), B(1));
    if (indexof(pilot, row) >= 0) {
      EACH(p, pairs(row)) set(seen, canonical(p), B(1));
    }
  }
  expect(size(map) == 54 && size(seen) == 45);
  expect(len(select_rows(false, 7, 0)) == 17 && same(select_rows(false, 7, 13), select_rows(false, 7, 13)) &&
         !same(select_rows(false, 7, 1), select_rows(false, 7, 2)));
  rejects(select_rows(false, 45, 0));
  J d = reference(), c = item(get(d, "cases"), 0);
  rejects(set(get(d, "identity"), "jar", S_("unknown")); verify(d, pilot));
  rejects(set(get(d, "identity"), "mapped", S_("")); verify(d, pilot));
  rejects(set(c, "script", S_("wrong")); verify(d, pilot));
  rejects(json_array_remove(get(c, "traces"), 0); verify(d, pilot));
  rejects(json_array_set(get(c, "traces"), 1, S_(hash("changed"))); verify(d, pilot));
  rejects(set(c, "observations", A()); verify(d, pilot));
  rejects(json_array_set(at(at(get(c, "observations"), 0), 0), 0, B(1)); verify(d, pilot));
  rejects(set(get(d, "identity"), "mapped", S_(hash("changed"))); replay(d, pilot));
  J w = regression();
  expect(!result && truth(get(w, "reduced_trigger_confirmed")) &&
         same(get(w, "reduced_trigger"), at(get(chest, "regressions"), 0)) &&
         !same(get(w, "trace"), get(w, "reduced_trace")));
  T output = scratch("result");
  publish(output, w);
  rejects(publish(output, w));
  expect(same(load(output), w));
  J candidate = projection(pilot);
  evaluate(candidate, NULL);
  expect(!result);
  J points = field(item(get(candidate, "cases"), 1), "observations");
  for (int i = 4; i <= 6; i++)
    json_array_set(points, i, reverse(item(points, i)));
  evaluate(candidate, NULL);
  expect(result == 1);
  rejects(json_array_remove(get(candidate, "cases"), 1); evaluate(candidate, NULL));
  result = 0;
}
static void check_sessions(void) {
  J d = data("inventory.evidence.json"), session = field(d, "session"), legs = field(session, "legs");
  J r = wire_grade(d, false);
  expect(!result && num(r, "ticks") == 100 && num(r, "checkpoints") == 16 && num(r, "positions") == 68);
  rejects(json_array_remove(get(d, "runs"), 0); wire_legs(d));
  rejects(stack_count("4:0:0", false));
  J client = field(get(legs, "deposit"), "client");
  rejects(json_array_remove(client, 0); set(d, "runs", copies(2, S_(hash(dump(session, JSON_SORT_KEYS)))));
          wire_grade(d, false));
  json_array_set(client, 2, S_(replace(strAt(client, 2), "4:8:0,-", "-,4:8:0")));
  set(d, "runs", copies(2, S_(hash(dump(session, JSON_SORT_KEYS)))));
  r = wire_grade(d, false);
  expect(result == 1 && eq(s(get(r, "criteria"), "synchronization"), fail));
  result = 0;
  J broken = data("inventory.evidence.json"), body = field(broken, "session"),
    server = field(get(get(body, "legs"), "deposit"), "server");
  EACH(line, server)
  if (linei)
    json_array_set(server, linei, S_(replace(text(line), "1:3:0 -", "1:2:0 -,4:1:0")));
  J start = field(get(get(body, "legs"), "interrupt"), "server");
  json_array_set(start, 0, S_(replace(strAt(start, 0), "4:8:0", "4:7:0")));
  set(broken, "runs", copies(2, S_(hash(dump(body, JSON_SORT_KEYS)))));
  J errors = get(wire_grade(broken, false), "criteria");
  STRS(k, "conservation", "isolation", "recovery", "stability") expect(eq(s(errors, k), fail));
  result = 0;
  for (int i = 0; i < 63; i++) {
    J state = copies(68, S_("-"));
    json_array_set(state, i, S_("4:9:0"));
    json_array_set(state, 66, S_("22:1:3"));
    J held = step(state, i);
    expect(eq(strAt(held, 67), "4:9:0") && eq(strAt(held, i), "-") && same(step(held, i), state));
  }
}
static J contract_node(T k, T reads, T writes) {
  return O("name", S_(k), "reads", words(reads), "writes", words(writes));
}
static void check_graph(void) {
  J world_ = data("graphs/world.json"), a = build_graph(world_, false), b = build_graph(world_, true);
  expect(size(get(a, "interactions")) == 18 && len(get(a, "external")) == 10 && len(get(a, "cases")) == 4 &&
         len(get(b, "cases")) == 8 && !same(get(a, "key"), get(b, "key")));
  J audit_ = audit(a, template_(a));
  KEY(k, audit_) expect(eq(s(get(audit_, k), "verdict"), open_state));
  J chain =
      O("schema", N(1), "game", S_("b1.7.3"), "variant", S_("vanilla"), "capsules",
        L(contract_node("source", "", "x"), contract_node("work", "x", "y"), contract_node("sink", "y", "")));
  J p = build_graph(chain, false), t = template_(p), points = field(item(get(t, "cases"), 0), "observations");
  T up = strAt(get(p, "external"), 0), down = strAt(get(p, "external"), 1);
  KEY(k, points) {
    STRS(side, "sent", "received") set(get(points, k), side, O("revision", N(8), "value", S_("test")));
  }
  J parents = get(get(points, down), "parents");
  expect(eq(s(get(audit(p, t), down), "verdict"), open_state));
  set(parents, up, N(8));
  expect(eq(s(get(audit(p, t), down), "verdict"), pass));
  set(parents, up, N(7));
  expect(eq(s(get(audit(p, t), down), "verdict"), fail));
  set(get(get(points, up), "received"), "value", S_("changed"));
  expect(eq(s(get(audit(p, t), up), "verdict"), fail));
  rejects(set(t, "plan", S_("wrong")); audit(p, t));
  rejects(set(chain, "schema", B(1)); build_graph(chain, false));
  J trial_ = composition(select_rows(false, 0, 0), "", true, false), control = get(trial_, "control"),
    faults = get(trial_, "calibration");
  expect(!result && same(get(control, "checks"), rules()) && num(control, "checkpoints") == 70 &&
         size(faults) == 3);
  KEY(k, faults) {
    J w = field(get(faults, k), "reduced");
    expect(num(w, "tick") == (eq(k, "loss") ? 59 : 60) &&
           eq(s(w, "rule"), eq(k, "order") ? "server" : "conservation") && truth(get(w, "confirmed")));
  }
  J order = get(get(faults, "order"), "reduced");
  expect(eq(s(order, "replay"), "./wl compose --case 13 --plant order") &&
         same(get(order, "actual"), reverse(get(order, "expected"))));
}
static void check_world(void) {
  J old = flags;
  flags = D();
  J pilot = world_batch();
  flags = O("all", A());
  J full = world_batch();
  flags = old;
  J table = lines(path(replay_dir(), "world.tsv"));
  expect(num(full, "questions") == 1224 && len(table) == 1224 && num(pilot, "questions") == 157);
  expect(same(get(pilot, "moments"), sub(get(full, "moments"), 0, 157)));
  EACH(m, get(full, "moments")) expect(eq(s(m, "script"), strAt(split(strAt(table, mi), "\t"), 0)));
  T dir = make_room("generated");
  J gen = L(S_(binary("questions")), S_("situations"), S_(path(replay_dir(), "tank/palette")), S_("2"),
            S_("1"), S_(dir));
  expect(
      !run(gen, NULL, NULL, NULL, NULL) &&
      eq(filehash(path(dir, "00000")), "8461bc91f154b7751089a9ab8815fc4eaa27f608cd70ac26dc82a907fbd3e241"));
  expect(run(gen, NULL, NULL, NULL, "/dev/null") == 2);
  rejects(complete_trace("t1", ""));
  rejects(complete_trace("t2", "t 1 2 3 4 5 1+ 1- 1 2\n"));
}
static void check_routes(void) {
  T hash_ = hash("route candidate"), shared = fmt("%s  pack/mods/machine.jar",hash("machine"));
  J baseline = L(S_(shared)), candidate = S_(fmt("%s  pack/mods/worldline-candidate.jar",hash_));
  expect(eq(matrix_inputs(baseline,L(candidate,S_(shared))),hash_));
  rejects(matrix_inputs(baseline,baseline));
  rejects(matrix_inputs(baseline,L(candidate,candidate,S_(shared))));
  rejects(matrix_inputs(baseline,L(candidate,S_(fmt("%s  pack/mods/other.jar",hash_)))));
  J spec = data("routes/mango.json"), plan = route_plan(spec, false);
  expect(len(get(plan, "cases")) == 12 && same(plan, route_plan(spec, true)));
  J probe = words("west east down up north south");
  J trace = L(S_("ROUTE start 777777 -56 25 159 118"), S_("ROUTE clock 4 4"), S_("ROUTE clock 20 21"),
              S_("ROUTE clock 260 261"));
  STRS(to, "chest", "macerator")
  EACH(face, probe) add(trace, S_(fmt("ROUTE row %s %s 1 1 0 0 0 126", to, text(face))));
  add(trace, S_("ROUTE done"));
  J ref = route_trace(plan, trace, "pinned"), sample = json_deep_copy(ref);
  expect(eq(s(route_report(plan, sample, ref), "verdict"), pass));
  expect(eq(s(route_report(plan, sample, NULL), "verdict"), open_state));
  J rows = field(sample, "cases"), first = field(at(rows, 0), "observation"),
    last = field(at(rows, 11), "observation");
  set(last, "stored", N(0));
  set(last, "ground", N(1));
  set(last, "first", N(0));
  expect(eq(s(route_report(plan, sample, ref), "verdict"), fail));
  set(sample, "inputs", S_("another-build"));
  expect(eq(s(route_report(plan, sample, ref), "verdict"), open_state));
  set(sample, "inputs", S_("pinned"));
  json_array_remove(rows, 11);
  expect(eq(s(route_report(plan, sample, ref), "verdict"), open_state));
  set(first, "ground", N(1));
  expect(eq(s(route_report(plan, sample, ref), "verdict"), fail));
  set(first, "stored", N(0));
  set(first, "first", N(0));
  expect(verdict(route_check(spec, "deliver", first, first, true)) == 1);
  expect(!verdict(route_check(spec, "reject", first, NULL, false)));
  set(first, "sent", N(0));
  expect(verdict(route_check(spec, "deliver", first, first, true)) == 2);
  set(first, "sent", N(1));
  set(first, "ready", B(0));
  expect(verdict(route_check(spec, "reject", first, NULL, false)) == 2);
  set(first, "ready", B(1));
  set(spec, "guest", B(1));
  set(first, "server_revision", N(5));
  set(first, "guest_revision", N(4));
  set(first, "guest_stored", N(0));
  expect(verdict(route_check(spec, "reject", first, NULL, false)) == 2);
  set(first, "guest_revision", N(5));
  set(first, "guest_stored", N(1));
  expect(verdict(route_check(spec, "reject", first, NULL, false)) == 1);
  add(rows, at(rows, 0));
  rejects(route_index(plan, sample));
  json_array_set(trace, 3, S_("ROUTE clock 260 21"));
  rejects(route_trace(plan, trace, "pinned"));
  set(at(get(spec, "sinks"), 0), "mod", S_("buildcraft-transport"));
  expect(len(get(route_plan(spec, false), "cases")) == 6);
  set(at(get(spec, "sinks"), 1), "accepts", L(S_("15:1")));
  rejects(route_plan(spec, false));
}
static void check_atlas(void) {
  J cases = lines(path(here, "atlas/answers.tsv"));
  expect(len(cases) == 28);
  EACH(test, cases) {
    J row = split(text(test), "\t"), cmd = L(S_(env("WL_EXEC")), S_("atlas"));
    expect(len(row) == 2);
    EACH(arg, words(strAt(row, 1))) add(cmd, arg);
    T out = scratch("atlas");
    expect(!run(cmd, NULL, NULL, out, NULL));
    need(eq(filehash(out), strAt(row, 0)), fmt("Atlas output changed: %s", strAt(row, 1)));
  }
  T exe = env("WL_EXEC");
  STRS(bad, "show atlas.unknown.a", "changed --since -3", "context chest --budget=0",
       "context chest --depth=4", "context chest --unsupported", "123 5 bad.html") {
    J cmd = L(S_(exe), S_("atlas"));
    EACH(arg, words(bad)) add(cmd, arg);
    expect(run(cmd, NULL, NULL, "/dev/null", "/dev/null") == 2);
  }
  T f = path(tmp, "sensitivity.tsv");
  T header = "game\tdomain\tmutant\tcase\tstatus\tline\ttick\tobservation\n";
  overwrite(f, fmt("%sb1.7.3\tsimulation\tm\tc\tdetected\t1\t2\tvalue\n", header));
  expect(eq(capture(L(S_(exe), S_("atlas"), S_("sensitivity"), S_(tmp))), readfile(f)));
  overwrite(f, fmt("%sb1.7.3\tsimulation\tm\tc\tinvalid\t1\t2\tvalue\n", header));
  rejects(atlas_sensitivity(tmp, false));
  T page = scratch("invalid.html");
  rejects(atlas_page(page, 1, 1, true, (str){"", 0}));
  expect(!exists(page));
  fprintf(stderr, "+ Atlas 28 offline responses and malformed input controls\n");
}
static void check_research(void) {
  J registered = evidence_records(), scores = sweep_summary(), proto = protocol_summary();
  expect(size(registered) == 51);
  expect(number(field(proto, "planned")) == 577 && number(field(proto, "historical_pass")) == 577);
  expect(number(field(scores, "cases")) == 308 && size(field(scores, "domains")) == 17);
  expect(number(field(field(scores, "status"), "detected")) == 218);
  expect(!research_id("../inputs") && !research_id("a:b"));
  T lab = scratch("test-intervention"), control = path(lab, "control"), candidate = path(lab, "candidate");
  expect(!mkdir(lab, 0700) && !mkdir(control, 0700) && !mkdir(candidate, 0700));
  overwrite(path(control, "observation"), "a");
  overwrite(path(candidate, "observation"), "b");
  T log = path(candidate, "out.log");
  T start = "SENSITIVITY_ARMED m\nSENSITIVITY_INSTALLED here\n";
  overwrite(log, start);
  expect(eq(classify_sweep(lab, "m", hash("a"), 0, D()), "inconclusive"));
  overwrite(log, fmt("%sSENSITIVITY_EXERCISED once\n", start));
  expect(eq(classify_sweep(lab, "m", hash("a"), 0, D()), "detected"));
  expect(eq(classify_sweep(lab, "m", hash("c"), 0, D()), "inconclusive"));
  expect(eq(classify_sweep(lab, "m", hash("a"), 1, D()), "inconclusive"));
  overwrite(path(candidate, "observation"), "a");
  expect(eq(classify_sweep(lab, "m", hash("a"), 0, D()), "survived"));
  fprintf(stderr,
          "+ 51 historical receipts, 577 protocol plans and 308 sensitivity records with witness controls\n");
}
static void run_checks(void) {
  check_research();
  check_atlas();
  check_routes();
  check_stalls();
  check_peer();
  I travel[]={80000000,40000000,1000000,50000000};
  J stats=trip_summary(travel,4);
  expect(num(stats,"at_least_50ms")==2 && num(stats,"median_ns")==40000000 &&
         num(stats,"p99_ns")==80000000 && num(stats,"busy_ns")==171000000);
  rejects(trip_summary(travel,0));
  rejects(trip_trace("Starting Minecraft server on 127.0.0.1:29821\nEXPEDITION meter pk\nEXPEDITION ready 2 320 seed=173\n",false,2,173,A(),2,NULL));
  rejects(trip_trace("Starting Minecraft server on 127.0.0.1:29821\nEXPEDITION meter pk\nEXPEDITION ready 4 320 seed=173\nSTEP 1 10 0\n",false,4,173,A(),4,NULL));
  TripMeter measured={0};
  trip_sample(&measured,"SAMPLE 0 19 8000000 44000000 123",30000000);
  expect(measured.total_gc==19 && measured.peak_heap==44000000 && measured.gc_windows==1);
  rejects(trip_meter(measured,"Copy",50000000));
  rejects(trip_sample(&measured,"SAMPLE 0 19 8000000 44000000 123",30000000));
  rejects(trip_trace("Starting Minecraft server on 127.0.0.1:29821\nEXPEDITION meter pk\nOBSERVE lanes=1 gc=Copy processors=6\n",false,50,173,A(),50,"G1 Young Generation"));
  check_catalog();
  check_archive();
  check_evidence();
  check_sessions();
  check_graph();
  check_world();
  fprintf(stderr, "+ native criteria, archive, discovery, 54 cases, wire recovery, graphs, calibration and "
                  "1224 world Moments\n");
}
