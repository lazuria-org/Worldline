package wl;

import static wl.Moments.*;

import java.io.*;
import java.nio.file.*;
import java.util.*;

/**
 * Small standalone regression runner. Run every assertion even when JVM assertions are disabled.
 */
class Checks extends Tool {
  final Path binary, slots;

  Checks(Path binary, Path slots) {
    this.binary = binary;
    this.slots = slots;
  }

  interface Attempt {
    void run() throws Exception;
  }

  static void yes(boolean value) {
    if (!value) throw new AssertionError("check failed");
  }

  static void eq(Object value, Object expected) {
    if (!Objects.equals(value, expected))
      throw new AssertionError("expected " + expected + ", got " + value);
  }

  static void rejects(Attempt body) throws Exception {
    try {
      body.run();
    } catch (IllegalArgumentException
        | IndexOutOfBoundsException
        | FileAlreadyExistsException
        | EOFException e) {
      return;
    }
    throw new AssertionError("invalid input accepted");
  }

  static Obj copy(Obj original) {
    return (Obj) parse(json(original));
  }

  static Set<Object> covered(List<Obj> rows) {
    var all = new HashSet<>();
    rows.forEach(r -> all.addAll(pairs(r)));
    return all;
  }

  void catalog() throws Exception {
    var profile = Criteria.PROFILES.o("electric-furnace-example");
    var sample = data("furnace.observations.json");
    var faults =
        obj(
            "conservation",
            List.of("ground", 1),
            "persistence",
            List.of("restored", List.of(0, 0)),
            "determinism",
            List.of("runs", List.of(1, 2)),
            "symmetry",
            List.of("original", "east"),
            "temporality",
            List.of("completions", 2),
            "boundaries",
            List.of("edge", 1),
            "concurrency",
            List.of("accepted", List.of(2, 1)),
            "synchronization",
            List.of("client", List.of(0)),
            "isolation",
            List.of("neighbor_after", 4),
            "recovery",
            List.of("recovered", List.of(0, 0)),
            "stability",
            List.of("samples", List.of(0, 33, 0)),
            "compatibility",
            List.of("ab", 2));
    eq(faults.keySet(), Criteria.CATALOG.keySet());
    var clean = Criteria.assess(binary, profile, sample);
    eq(clean.size(), 12);
    eq(verdict(clean.values()), 0);
    for (var rule : faults.keySet()) {
      var broken = copy(sample);
      var pair = faults.a(rule);
      String key = (String) pair.getFirst();
      broken.o(rule).put(key, pair.getLast());
      eq(Criteria.assess(binary, profile, broken), clean.copy().with(rule, FAIL));
      broken.o(rule).remove(key);
      var result = Criteria.assess(binary, profile, broken);
      eq(result.get(rule), OPEN);
      eq(verdict(result.values()), 2);
    }
    Object[][] bad = {
      {"conservation", "material", "ore"},
      {"conservation", "before", false},
      {"persistence", "operation", "reopen"},
      {"determinism", "runs", List.of(3)},
      {"compatibility", "invariant", "other"},
      {"concurrency", "accepted", List.of(1)},
      {"stability", "samples", List.of(12)},
      {"temporality", "start", -1}
    };
    for (var change : bad) {
      String k = (String) change[0];
      var row = sample.o(k).copy().with((String) change[1], change[2]);
      eq(Criteria.check(binary, k, profile, row), OPEN);
    }
    eq(verdict(List.of()), 2);
    eq(verdict(List.of(FAIL, OPEN)), 1);
    rejects(() -> Criteria.assign(obj("capabilities", List.of("inventry"))));
    rejects(() -> Criteria.assign(profile.copy().with("delay", true)));
    rejects(() -> Criteria.assess(binary, Criteria.PROFILES.o("chest"), sample));
    eq(
        Criteria.assess(binary, profile.copy().with("created", 0), sample).get("conservation"),
        FAIL);
  }

  static void archive() throws Exception {
    var variants =
        new HashMap<>(Map.of("a", Set.of("s", "x"), "b", Set.of("s"), "vanilla", Set.of("s", "x")));
    eq(Archive.paired(variants, List.of("a", "b")).a("common_inputs"), List.of());
    variants.put("b+a", Set.of("s", "y"));
    eq(Archive.paired(variants, List.of("a", "b")).a("common_inputs"), List.of("s"));
    try (var t = new Temp()) {
      var script = Files.writeString(t.at("s"), "first");
      String original = "client-trace 1\nscript " + hash(script) + "\nend 3\n";
      var trace = Files.writeString(t.at("t"), original);
      String expected = hash(trace);
      var side = Files.writeString(t.at("h"), expected + "\n");
      yes(Archive.matches(script, side, trace, expected));
      Files.writeString(script, "changed");
      yes(!Archive.matches(script, side, trace, expected));
      Files.writeString(script, "first");
      Files.writeString(trace, original + "extra");
      Files.writeString(side, hash(trace));
      yes(!Archive.matches(script, side, trace, expected));
      Files.writeString(trace, original);
      yes(!Archive.matches(script, side, trace, expected));
      Files.writeString(t.at("PIN"), "jdk=temurin-21.0.12+8\n");
      rejects(() -> Archive.cases(t.dir, "a".repeat(64)));
      rejects(() -> Archive.properties("jdk=8\njdk=21"));
      String row = "example " + "b".repeat(64) + "\n";
      var shared = Files.writeString(t.at("traces.sha256"), row);
      eq(Archive.shared(t.dir), Map.of("example", "b".repeat(64)));
      eq(Archive.loaderStem(Archive.SERVER, "world-only"), "m1-world");
      eq(Archive.loaderStem(Archive.SERVER, "generated-inputs"), "m2-inputs");
      eq(Archive.loaderStem(Archive.CLIENT, "world-only"), "world-only");
      eq(Archive.loaderStem(Archive.CLIENT, "generated-inputs"), "generated-inputs");
      eq(Archive.loaderStem(Archive.SERVER, "world-only-extra"), "world-only-extra");
      var seen = new HashMap<String, String>();
      var absent = Archive.inherited(t.dir, t.dir, Archive.SERVER, "unknown", seen);
      eq(absent.n("linked"), 0);
      eq(absent.n("eligible"), 0);
      var receipts = Files.createDirectory(t.at("receipts"));
      Files.writeString(receipts.resolve("freeze.properties"), "unreviewed");
      var drift = Archive.inherited(t.dir, t.dir, Archive.SERVER, "unknown", seen);
      eq(drift.get("reason"), "loader receipt awaiting review");
      yes(seen.isEmpty());
      Files.writeString(shared, row + row);
      rejects(() -> Archive.shared(t.dir));
    }
  }

  static void machines() throws Exception {
    try (var t = new Temp()) {
      var entities =
          Files.writeString(
              t.at("block-entities.tsv"), "class\tinventory\nBox\ttrue\nMotor\tfalse\n");
      var lines = new StringBuilder("mod\tid\tmeta\tkey\tblock_entity_class\n");
      for (int i = 0; i < 30; i++) lines.append("example\t42\t" + i + "\tmachine" + i + "\tBox\n");
      Files.writeString(t.at("blocks.tsv"), lines);
      var f = Criteria.PROFILES.o("electric-furnace-example");
      var items = Criteria.discover(t.dir, obj("example:42:0", f)).data();
      eq(items.size(), 30);
      eq(Set.copyOf(items.o("example:42:0").a("criteria")), Criteria.CATALOG.keySet());
      for (int i = 1; i < 30; i++) {
        var rules = items.o("example:42:" + i).a("criteria");
        yes(
            rules.containsAll(List.of("conservation", "compatibility"))
                && !rules.contains("temporality"));
      }
      rejects(() -> Criteria.discover(t.dir, obj("example:42:91", f)));
      Files.writeString(entities, "class\tinventory\nBox\tunknown\n");
      rejects(() -> Criteria.discover(t.dir, obj()));
    }
  }

  void plansAndEvidence() throws Exception {
    var small = plans(AXES, false);
    var all = select(true);
    eq(small.size(), 9);
    eq(all.size(), 54);
    var unique = new HashSet<>();
    for (var row : all) unique.add(script(row));
    eq(unique.size(), 54);
    eq(covered(small), covered(all));
    eq(covered(small).size(), 45);
    eq(select(false, 7, 0).size(), 17);
    eq(select(false, 7, 13), select(false, 7, 13));
    yes(!select(false, 7, 1).equals(select(false, 7, 2)));
    eq(plan(select(false), List.of("A", "B")).n("trials"), 40);
    rejects(() -> plan(small, List.of("A", "A")));
    rejects(() -> select(false, 45, 0));
    rejects(() -> script(small.getFirst().copy().with("x", -1)));
    var witness = Replay.regression(binary);
    eq(witness.code(), 0);
    var w = witness.data();
    yes(w.b("reduced_trigger_confirmed"));
    eq(w.get("reduced_trigger"), CHEST.a("regressions").getFirst());
    yes(!w.get("trace").equals(w.get("reduced_trace")));
    rejects(() -> reduce(small.getFirst(), r -> false));
    try (var t = new Temp()) {
      var out = t.at("proposal");
      publish(out, w);
      rejects(() -> publish(out, obj()));
      eq(load(out), w);
    }
    var rows = select(false);
    for (int i = 0; i < 7; i++) {
      var d = load(Replay.PIN);
      var c = d.rows("cases").getFirst();
      switch (i) {
        case 0 -> d.o("identity").put("jar", "unknown");
        case 1 -> d.o("identity").put("mapped", "");
        case 2 -> c.put("script", "wrong");
        case 3 -> c.put("traces", Collections.nCopies(3, "a".repeat(64)));
        case 4 -> c.a("traces").set(1, "f".repeat(64));
        case 5 -> c.put("observations", List.of());
        case 6 -> list(list(c.a("observations").getFirst()).getFirst()).set(0, true);
      }
      rejects(() -> Replay.verify(d, rows));
    }
    var wrong = load(Replay.PIN);
    wrong.o("identity").put("mapped", "a".repeat(64));
    rejects(() -> Replay.replay(binary, wrong, rows));
    for (var runs :
        List.of(
            Collections.nCopies(3, bytes("a")),
            List.of(bytes("a"), bytes("a"), bytes("a"), bytes("b")),
            Collections.nCopies(4, bytes("lockstep-trace 2\n"))))
      rejects(() -> Replay.receipt(rows.getFirst(), runs));
    var evidence = load(Replay.PIN);
    var cover = Replay.coverage(evidence);
    eq(cover.code(), 2);
    var states = cover.data().o("criteria");
    eq(states.get("synchronization"), OPEN);
    eq(states.get("persistence"), OPEN);
    eq(states.get("concurrency"), PASS);
    list(list(evidence.rows("cases").get(1).a("observations").get(4)).get(1)).set(1, 5);
    eq(Replay.coverage(evidence).code(), 1);
    var candidate = load(Replay.PIN);
    candidate.remove("identity");
    candidate.rows("cases").forEach(c -> c.remove("traces"));
    eq(Replay.evaluate(binary, candidate, null).code(), 0);
    for (var point : candidate.rows("cases").get(1).a("observations").subList(4, 7))
      Collections.reverse(list(point));
    eq(Replay.evaluate(binary, candidate, null).code(), 1);
    candidate.a("cases").removeLast();
    rejects(() -> Replay.evaluate(binary, candidate, null));
  }

  void sessions() throws Exception {
    var result = Session.judge(binary, slots, false);
    eq(result.code(), 0);
    eq(result.data().n("ticks"), 100);
    eq(result.data().n("checkpoints"), 16);
    eq(result.data().n("positions"), 68);
    var full = Replay.combined(binary, slots, null);
    eq(full.code(), 0);
    eq(full.data().o("criteria").size(), 9);
    eq(full.data().o("lockstep"), obj("boundaries", 36, "concurrency", 18, "determinism", 54));
    var moved = data("inventory.evidence.json").o("session");
    var client = moved.o("legs").o("deposit").a("client");
    client.set(2, client.get(2).toString().replaceFirst("4:8:0,-", "-,4:8:0"));
    var r = new Session(binary, slots).grade(Session.receipt(moved, moved));
    eq(r.code(), 1);
    eq(r.data().o("criteria").get("synchronization"), FAIL);
    eq(r.data().o("criteria").get("conservation"), PASS);
    var broken = data("inventory.evidence.json").o("session");
    var legs = broken.o("legs");
    var rows = legs.o("deposit").a("server");
    rows.subList(1, rows.size()).replaceAll(v -> v.toString().replace("1:3:0 -", "1:2:0 -,4:1:0"));
    var start = legs.o("interrupt").a("server");
    start.set(0, start.getFirst().toString().replace("4:8:0", "4:7:0"));
    r = new Session(binary, slots).grade(Session.receipt(broken, broken));
    eq(r.code(), 1);
    for (var k : List.of("conservation", "isolation", "recovery", "stability"))
      eq(r.data().o("criteria").get(k), FAIL);
    var proof = data("inventory.evidence.json");
    proof.a("runs").removeLast();
    rejects(() -> Session.verify(proof));
    var partial = proof.o("session").o("legs").o("deposit");
    partial.a("client").removeLast();
    rejects(() -> new Session(binary, slots).leg("deposit", partial));
    rejects(() -> Session.stacks("4:0:0", 1));
    rejects(() -> Session.receipt(obj(), proof.o("session")));
    var arms = data("recipe.evidence.json").o("arms");
    eq(ModPair.conflict(arms, ModPair.NAMES), FAIL);
    eq(ModPair.judge(4, false, false).code(), 1);
    eq(ModPair.judge(4, true, false).code(), 0);
    arms.rows("ab").getLast().a("hot").set(8, "-");
    eq(ModPair.conflict(arms, ModPair.NAMES), OPEN);
    arms.remove("b");
    eq(ModPair.conflict(arms, ModPair.NAMES), OPEN);
    for (int i = 0; i < 63; i++) {
      var state = new ArrayList<>(Collections.nCopies(68, "-"));
      state.set(i, "4:9:0");
      state.set(66, "22:1:3");
      var held = Session.step(slots, state, i, "left");
      eq(held.getLast(), "4:9:0");
      eq(held.get(i), "-");
      eq(Session.step(slots, held, i, "left"), state);
      if (i == 62) {
        var right = Session.step(slots, state, i, "right");
        eq(right.get(i), "4:4:0");
        eq(right.getLast(), "4:5:0");
      }
    }
  }

  static void wireFormat() throws Exception {
    var record = obj("z", List.of(true, 42, "line\n\\", "?"), "a", null);
    eq(parse(json(record)), record);
    eq(parse(pretty(record)), record);
    eq(canonical(record), canonical(obj("a", null, "z", record.get("z"))));
    rejects(() -> parse("{\"a\":1,\"a\":2}"));
    rejects(() -> parse("true false"));
    rejects(() -> parse("NaN"));
    rejects(() -> parse("[1,]"));
    rejects(() -> new Options("compose", List.of("--plan", "--live", "--template")));
    rejects(() -> new Options("compose", List.of("--all", "--case", "2")));
    rejects(() -> new Options("echo", List.of("--live", "--candidate", "candidate")));
  }

  static void runAll(Path binary, Path slots) throws Exception {
    var test = new Checks(binary, slots);
    wireFormat();
    test.catalog();
    archive();
    machines();
    test.plansAndEvidence();
    test.sessions();
    System.err.println("+ criteria, archives, discovery, chest evidence, sessions and recipes");
    GraphChecks.runAll(binary, slots);
    MomentChecks.runAll(binary, slots);
  }
}
