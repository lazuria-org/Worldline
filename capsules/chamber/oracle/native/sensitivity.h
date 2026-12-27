/* A difference without a matching control and activation witness is inconclusive. */
static T terrain_pin(T dir, T name) {
  T found = NULL;
  STRS(filename, "digests.sha256", "origin-halo-digests.sha256", "real-start-digests.sha256",
       "targeted-digests.sha256") {
    T f = path(dir, filename);
    if (!regular(f))
      continue;
    EACH(line, lines(f)) {
      T raw = text(line);
      if (*raw == '#' || blank(raw))
        continue;
      J a = words(raw);
      need(len(a) == 3, "bad terrain receipt");
      T dim = strAt(a, 1);
      if (eq(name, fmt("%s-%s", strAt(a, 0), eq(dim, "0") ? "o" : eq(dim, "-1") ? "n" : "e"))) {
        need(!found, "ambiguous terrain receipt");
        found = strAt(a, 2);
      }
    }
  }
  need(found, "missing terrain receipt");
  return found;
}
static T census_pin(T dir) {
  J data_ = A();
  STRS(name, "entities/attributes", "entities/drops", "entities/combat", "entities/knockback",
       "entities/despawn", "entities/spawn_conditions", "entities/biome_spawns", "entities/manifest",
       "items/attributes", "items/tool_mining", "items/use_behavior", "items/crafting",
       "items/crafting_summary", "items/manifest") {
    T rel = fmt("%s.tsv", name);
    add(data_, S_(fmt("=== %s ===\n", rel)));
    add(data_, S_(readfile(path(dir, rel))));
  }
  return hash(join(data_, ""));
}
static T smoke_answer(T id) {
  J row = field(protocol_rows("suite"), id);
  return fmt("%s\tPASS\t%s\t%s\n", id, strAt(row, 2), strAt(row, 3));
}
static T sensitivity_pin(T work, T mode, T game, T id) {
  T base = path(work, fmt("evidence/%s/vanilla", game));
  if (eq(mode, "terrain"))
    return terrain_pin(path(base, "worldgen"), id);
  if (eq(mode, "saves"))
    return filehash(path(base, fmt("saves/%s.digest", id)));
  if (eq(mode, "render"))
    return filehash(
        path(path(base, "rendering"), eq(id, "options") ? "client-options.txt" : fmt("%s.evidence", id)));
  if (eq(mode, "census"))
    return census_pin(path(work, "census/functional"));
  if (eq(mode, "protocol"))
    return eq(game, "b1.7.3") ? hash(smoke_answer(id))
                              : filehash(path(base, fmt("protocol/traces/%s.txt", id)));
  if (eq(mode, "wire")) {
    T where = path(base, "wire");
    if (!eq(id, "single"))
      where = path(where, id);
    T trace = readfile(path(where, "session.trace")), state = readfile(path(where, "client-state.txt"));
    need(eq(hash(trace), trim(readfile(path(where, "session.sha256")))) &&
             eq(hash(state), trim(readfile(path(where, "client-state.sha256")))),
         "wire evidence drift");
    return hash(fmt("%s%s", trace, state));
  }
  T domain = eq(mode, "lockstep")     ? "server-simulation"
             : eq(mode, "clientstep") ? "client-simulation"
             : eq(mode, "seams")      ? "client-seams"
                                      : "lighting";
  T side = path(base, fmt("%s/%s.sha256", domain, id));
  if (eq(mode, "clientstep") && !regular(side))
    side = path(base, fmt("client-simulation/connect/%s.sha256", id));
  return trim(readfile(side));
}
static T classify_sweep(T dir, T name, T expected, int rc, J report) {
  T control = path(dir, "control/observation"), candidate = path(dir, "candidate/observation");
  if (!regular(control) || !eq(filehash(control), expected) || !directory(path(dir, "candidate")))
    return "inconclusive";
  set(report, "control", S_(expected));
  int armed = 0, installed = 0, hits = 0;
  T arm = fmt("SENSITIVITY_ARMED %s", name);
  EACH(file, children(path(dir, "candidate"))) {
    if (!suffix(text(file), ".log"))
      continue;
    EACH(line, lines(path(path(dir, "candidate"), text(file)))) {
      T msg = text(line);
      if (eq(msg, arm))
        armed++;
      if (prefix(msg, "SENSITIVITY_INSTALLED "))
        installed++;
      if (prefix(msg, "SENSITIVITY_EXERCISED ")) {
        if (!hits)
          set(report, "witness", line);
        hits++;
      }
    }
  }
  set(report, "armed", N(armed));
  set(report, "installed", N(installed));
  set(report, "activations", N(hits));
  if (rc || !armed || !installed || hits > armed || !regular(candidate))
    return "inconclusive";
  T got = filehash(candidate);
  set(report, "candidate", S_(got));
  if (!hits)
    return eq(got, expected) ? "not-exercised" : "inconclusive";
  return eq(got, expected) ? "survived" : "detected";
}
static int sweep_protocol(T dir, T work, T id) {
  T driver = path(dir, "diagnostic-server.sh"), resources = path(dir, "resources");
  copy_file(path(root, "capsules/suite/oracle/runtime/diagnostic-server.sh"), driver);
  need(!chmod(driver, 0700) && !mkdir(resources, 0700), "cannot stage diagnostic server");
  J unpack =
      L(S_("unzip"), S_("-qq"), S_(path(env("WL_RUNTIME"), "inputs/artifacts/minecraft-b1.7.3-server.jar")),
        S_("-x"), S_("*.class"), S_("META-INF/*"));
  if (run(unpack, resources, NULL, NULL, NULL))
    return 2;
  need(!setenv("WORLDLINE_EXTERNAL_SERVER", driver, 1) &&
           !setenv("WORLDLINE_EXTERNAL_TIMEOUT_SECONDS", "75", 1),
       "diagnostic server");
  STRS(arm, "control", "candidate") {
    T where = path(dir, arm), output = path(where, "runner.log");
    need(!setenv("WL_ARM", arm, 1) && !mkdir(where, 0700), "cannot prepare arm");
    J cmd = proof_driver("protocol", id, "b1.7.3");
    if (run(cmd, work, NULL, output, NULL) ||
        !strstr(readfile(output), fmt("WORLDLINE_EXTERNAL_CONFORMANCE=%s\tPASS\t", id)))
      return 2;
    FILE *f = create(path(where, "observation"));
    fputs(smoke_answer(id), f);
    finish(f);
  }
  return 0;
}
static int run_sensitivity(int argc, char **argv) {
  need(argc == 3 || argc == 4, "sensitivity MUTANT [CASE]");
  J row = NULL;
  EACH(item_, sweep_rows()) {
    if (!eq(s(item_, "mutant"), argv[2]) || (argc == 4 && !eq(s(item_, "case"), argv[3])))
      continue;
    need(!row, "specify the case for this mutant");
    row = item_;
  }
  need(row, "unknown sensitivity test");
  T game = s(row, "game"), mode = s(row, "domain"), id = s(row, "case"), name = s(row, "mutant");
  need(research_id(name) && research_id(id), "invalid sensitivity selector");
  T work = prepare_proof(), base = path(work, ".worldline/sensitivity"), dir = path(base, "trial");
  T expected = sensitivity_pin(work, mode, game, id);
  need(hex_digest(expected) && !mkdir(base, 0700) && !mkdir(dir, 0700), "invalid diagnostic inputs");
  STRS(lib, "hooks.jar", "lockstep-agent.jar")
  copy_file(path(path(env("WL_RUNTIME"), "bin"), lib), path(dir, lib));
  /* The diagnostic catalog targets the mapped workspace on the modular JVM.
   * Java 8 verification has its own stamped recompile, never substitute it. */
  unsetenv("WORLDLINE_TWIN_JAVA");
  unsetenv("WORLDLINE_GAME_JAVA");
  unsetenv("DISPLAY");
  unsetenv("WAYLAND_DISPLAY");
  unsetenv("XAUTHORITY");
  need(!setenv("WORLDLINE_SENSITIVITY_DIR", dir, 1) && !setenv("WORLDLINE_SENSITIVITY_MUTANT", name, 1) &&
           !setenv("WORLDLINE_SENSITIVITY_SHA256", expected, 1),
       "sensitivity environment");
  int rc;
  if (eq(mode, "protocol") && eq(game, "b1.7.3"))
    rc = sweep_protocol(dir, work, id);
  else {
    J cmd = proof_driver(mode, fmt("sensitivity-%s", id), game);
    if (eq(mode, "wire") && !eq(id, "single")) {
      add(cmd, S_("--session"));
      add(cmd, S_(id));
    }
    rc = run(cmd, work, NULL, "/dev/stderr", NULL);
  }
  J out = O("row", row, "expected", S_(expected), "driver_exit", N(rc));
  T status_ = classify_sweep(dir, name, expected, rc, out);
  set(out, "observed", S_(status_));
  puts(dump(out, JSON_INDENT(2)));
  return eq(status_, "detected") ? 0 : eq(status_, "survived") ? 1 : 2;
}
