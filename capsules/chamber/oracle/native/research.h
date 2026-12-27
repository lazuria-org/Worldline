/* The registry is useful offline. All live JVM work uses disposable working
 * copies and cannot promote new observations into this index. */
static T research(T file) { return path(path(root, "capsules/suite/oracle/proofs"), file); }
static bool research_id(T id) {
  return *id && isalnum((unsigned char)*id) &&
         !id[strspn(id, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._+")];
}
static bool hex_digest(T value) { return strlen(value) == 64 && strspn(value, "abcdef0123456789") == 64; }
static J evidence_records(void) {
  J m = properties(research("evidence/manifest.properties")), out = D();
  EACH(g, split(s(m, "games"), ",")) {
    T game = text(g), pre = eq(game, s(m, "game")) ? "" : fmt("%s.", game);
    EACH(entry, split(s(m, fmt("%sentries", pre)), ",")) {
      T id = fmt("%s/%s", game, text(entry));
      J pair = split(text(entry), "/");
      need(len(pair) == 2 && research_id(game) && research_id(strAt(pair, 0)) &&
               research_id(strAt(pair, 1)) && !get(out, id),
           "invalid evidence key");
      T file = fmt("evidence/%s/PIN", id);
      T ref = eq(game, s(m, "game")) ? text(entry) : id;
      need(eq(file, s(m, fmt("%s.pin", ref))), "misdirected evidence reference");
      J p = properties(research(file));
      need(eq(game, s(p, "game")) && eq(s(p, "variant"), strAt(pair, 0)) &&
               eq(s(p, "domain"), strAt(pair, 1)) && hex_digest(s(p, "evidence.sha256")),
           "misidentified evidence");
      set(out, id,
          O("jdk", field(p, "jdk"), "evidence", field(p, "evidence.sha256"), "pin",
            S_(filehash(research(file)))));
    }
  }
  return out;
}
static J protocol_rows(T name) {
  J out = D();
  EACH(row, lines(research(fmt("evidence/b1.7.3/vanilla/protocol/%s.tsv", name)))) {
    T line = text(row);
    if (blank(line) || *line == '#' || prefix(line, "smoke\t") || prefix(line, "row\t"))
      continue;
    J cols = split(line, "\t");
    T id = strAt(cols, 0);
    need(len(cols) >= 4 && research_id(id) && !get(out, id) && hex_digest(strAt(cols, 2)),
         "invalid protocol row");
    set(out, id, cols);
  }
  return out;
}
static J protocol_summary(void) {
  J suite = protocol_rows("suite"), ledger = protocol_rows("ledger");
  int passed = 0;
  EACH(key, keys(suite)) {
    J row = field(ledger, text(key));
    passed += eq(strAt(row, 1), "PASS");
  }
  need(size(suite) == size(ledger), "unmatched protocol row");
  return O("planned", N(size(suite)), "historical_pass", N(passed));
}
static J research_census(void) {
  J out = D();
  EACH(row, tsv(research("census/unreachable/account.tsv"), "part total tested copies called")) {
    T part = s(row, "part");
    J counts = D();
    STRS(key, "total", "tested", "copies", "called") set(counts, key, N(integer(s(row, key))));
    set(out, part, counts);
  }
  STRS(side, "server", "client") {
    T file = path(env("WL_ARCHIVE"), fmt("%s.xml", side));
    T expected = eq(side, "server") ? "75ab458896bf17427eabf298708b2edd4e95ec2e2b7bc6225351d5a7837069ed"
                                    : "2151872b682c0e01ced6f6c6398423c5b6632948932e837c567083424c7f47d9";
    if (!regular(file))
      continue;
    need(eq(filehash(file), expected), "unreviewed coverage report");
    /* The archived JaCoCo reports finish with aggregate report counters. */
    T xml = readfile(file), last = NULL;
    while ((xml = strstr(xml, "<counter type=\"BRANCH\""))) {
      last = xml;
      xml++;
    }
    unsigned missed, hit;
    need(last && sscanf(last, "<counter type=\"BRANCH\" missed=\"%u\" covered=\"%u\"", &missed, &hit) == 2,
         "missing aggregate");
    set(field(out, side), "jacoco", O("covered", N(hit), "missed", N(missed), "report", S_(expected)));
  }
  return O("scope", S_("historical reachability account, optional raw JaCoCo reports"), "parts", out,
           "protocol", protocol_summary());
}
static J sweep_rows(void) {
  return tsv(research("oracles/harness/sensitivity/atlas-sweep.tsv"),
             "game domain mutant defect_class status case note");
}
static void tally(J out, T key) { set(out, key, N(get(out, key) ? number(get(out, key)) + 1 : 1)); }
static J sweep_summary(void) {
  J rows = sweep_rows(), status = D(), domains = D();
  EACH(r, rows) {
    T key = fmt("%s/%s", s(r, "game"), s(r, "domain"));
    if (!get(domains, key))
      set(domains, key, D());
    tally(field(domains, key), s(r, "status"));
    tally(status, s(r, "status"));
  }
  return O("scope", S_("recorded sensitivity, no JVM execution"), "cases", N(len(rows)), "status", status,
           "domains", domains);
}
static T prepare_proof(void) {
  T r = env("WL_RUNTIME");
  need(regular(path(r, "bin/drivers/ServerLockstep.class")) && directory(path(r, "inputs")),
       "install the private runtime first");
  unsetenv("GIT_DIR");
  unsetenv("GIT_WORK_TREE");
  unsetenv("GIT_INDEX_FILE");
  unsetenv("WORLDLINE_EXTERNAL_SERVER");
  unsetenv("WORLDLINE_LOCKSTEP_EVIDENCE_ROOT");
  unsetenv("WORLDLINE_VERIFY_EVIDENCE");
  unsetenv("WORLDLINE_SENSITIVITY_CONTROL");
  unsetenv("WORLDLINE_SENSITIVITY_MUTANT");
  unsetenv("WORLDLINE_SENSITIVITY_SHA256");
  unsetenv("WORLDLINE_SENSITIVITY_DIR");
  need(!setenv("WORLDLINE_TWIN_JAVA", env("GAME_JDK"), 1) && !setenv("WORLDLINE_VERIFY", "full", 1),
       "experiment environment");
  need(!run(L(S_("bash"), S_(path(root, "capsules/suite/oracle/runtime/prepare.sh"))), NULL, NULL, NULL, NULL),
       "cannot stage JVM inputs");
  return path(tmp, "experiment");
}
static J proof_driver(T mode, T selector, T game) {
  J cmd = L(S_(path(env("JAVA_HOME"), "bin/java")), S_("-Xmx1g"));
  T entry = NULL;
  if (eq(mode, "lockstep") || eq(mode, "lighting"))
    entry = "ServerLockstep";
  else if (eq(mode, "clientstep") || eq(mode, "seams"))
    entry = "oracles/client-simulation/ClientLockstep.java";
  else if (eq(mode, "terrain"))
    entry = "oracles/worldgen/TerrainOracle.java";
  else if (eq(mode, "wire"))
    entry = "oracles/wire/WireOracle.java";
  else if (eq(mode, "saves"))
    entry = "oracles/saves/SavesOracle.java";
  else if (eq(mode, "render"))
    entry = "oracles/rendering/RenderOracle.java";
  else if (eq(mode, "realtime"))
    entry = "oracles/realtime/RealtimeOracle.java";
  else if (eq(mode, "census"))
    entry = "census/functional/recorder/EntityItemCensus.java";
  else if (eq(mode, "protocol") && eq(game, "1.2.5"))
    entry = "oracles/protocol/protocol125/Protocol29Oracle.java";
  else if (eq(mode, "protocol"))
    entry = eq(selector, "preflight") ? "ProtocolPreflight" : "ExternalConformance";
  else
    stop("unknown proof domain");
  if (!suffix(entry, ".java")) {
    add(cmd, S_("-cp"));
    add(cmd, S_(path(env("WL_RUNTIME"), "bin/drivers")));
  }
  add(cmd, S_(entry));
  if (!eq(entry, "ProtocolPreflight"))
    add(cmd, S_(selector));
  if (eq(game, "1.2.5") && !eq(mode, "protocol")) {
    need(!eq(mode, "census") && !eq(mode, "render") && !eq(mode, "realtime") && !eq(mode, "lighting"),
         "no such proof for 1.2.5");
    add(cmd, S_("--game"));
    add(cmd, S_(game));
  }
  return cmd;
}
static int run_proof(int argc, char **argv) {
  T game = "b1.7.3";
  if (argc >= 5 && eq(argv[argc - 2], "--game")) {
    game = argv[argc - 1];
    argc -= 2;
    need(eq(game, "1.2.5") || eq(game, "b1.7.3"), "unknown game");
  }
  need(argc == 3 || argc == 4, "see ./wl proof --help");
  T mode = argv[2], id = argc == 4 ? argv[3] : "verify", sel = id, pin = NULL;
  need(research_id(id), "invalid case");
  if (eq(mode, "server"))
    mode = "lockstep";
  if (eq(mode, "client"))
    mode = "clientstep";
  if (eq(mode, "lighting")) {
    need(eq(id, "verify"), "use lighting verify");
    sel = "verify-lighting";
  } else if (eq(mode, "protocol") && eq(game, "b1.7.3")) {
    need(eq(id, "preflight") || eq(id, "verify"), "protocol preflight or verify");
    if (eq(id, "verify"))
      sel = "--qualify=vanilla/protocol";
  } else if (eq(mode, "seams"))
    sel = eq(id, "verify") ? "seams-verify" : fmt("seams-verify:%s", id);
  else if (!eq(id, "verify")) {
    if (eq(mode, "lockstep") || eq(mode, "clientstep")) {
      T domain = eq(mode, "lockstep") ? "server-simulation" : "client-simulation";
      if (prefix(id, "verify-")) {
        need(get(evidence_records(), fmt("%s/%s/%s", game, id + 7, domain)), "unknown variant");
      } else {
        T side = research(fmt("evidence/%s/vanilla/%s/%s.sha256", game, domain, id));
        need(regular(side), "unregistered simulation case");
        if (eq(mode, "lockstep")) {
          pin = trim(readfile(side));
          need(hex_digest(pin), "invalid server hash");
        } else
          sel = fmt("verify:%s", id);
      }
    } else
      need((eq(mode, "wire") && eq(id, "replay-verify")) ||
               (eq(mode, "render") && (eq(id, "options-verify") || eq(id, "scenes"))) ||
               (eq(mode, "realtime") && eq(id, "check")),
           "use verify for this domain");
  }
  J cmd = proof_driver(mode, sel, game);
  T dir = prepare_proof();
  int rc = run(cmd, dir, NULL, NULL, NULL);
  if (rc)
    return rc;
  if (pin) {
    T file = path(dir, fmt(".worldline/lockstep/%s%s.trace", eq(game, "1.2.5") ? "1.2.5/" : "", id));
    need(regular(file), "server driver produced no trace");
    if (!eq(filehash(file), pin)) {
      fprintf(stderr, "server twins differ from the reviewed answer\n");
      return 1;
    }
    printf("Matched frozen trace %s\n", pin);
  }
  return 0;
}
