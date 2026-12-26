package wl;

import static wl.Moments.*;

import java.io.*;
import java.nio.file.*;
import java.util.*;

/** Compare each stage with the immutable server trace, independently of the worker. */
final class Composition extends Tool {
  static final List<String> FAULTS = List.of("order", "stale", "loss");
  static final List<String> STAGES =
      List.of("before", "pickup", "deposit", "reopen", "claim", "return", "probe");

  static Obj rules() {
    return obj("layout", PASS, "conservation", PASS, "server", PASS);
  }

  final Path binary, slots, storage;
  final Map<String, Obj> lookup;

  Composition(Path binary, Path slots, Path storage, Map<String, Obj> lookup) {
    this.binary = binary;
    this.slots = slots;
    this.storage = storage;
    this.lookup = lookup;
  }

  static int[] counts(List<String> items, int width, Obj checks) {
    require(items.size() == width, "incomplete slot view");
    var counts = new int[width];
    for (int i = 0; i < width; i++) {
      String item = items.get(i);
      if (item.equals("-")) continue;
      Session.stacks(item, 1);
      boolean material = item.startsWith("4:") && item.endsWith(":0");
      if (i != 0 && i != 40 || !material) checks.put("layout", FAIL);
      if (material) counts[i] = Replay.count(item);
    }
    return counts;
  }

  static Obj compare(Path binary, Obj c, List<Obj> frames) throws Exception {
    var axes = c.o("axes");
    int[] ticks = {29, 30, axes.n("deposit"), 59, 60, 65, 69};
    require(frames.size() == 7 && c.a("observations").size() == 7, "incomplete timeline");
    var checks = rules();
    Obj first = null;
    for (int i = 0; i < 7; i++) {
      var f = frames.get(i);
      var players = f.o("players");
      var result = rules();
      var actors =
          axes.s("interaction").equals("contend")
              ? cmd("0", "1")
              : cmd(i >= 3 && axes.s("interaction").equals("drop-link") ? "1" : "0");
      require(
          f.n("tick") == ticks[i] && players.keySet().equals(Set.copyOf(actors)),
          "unexpected tick or player");
      int stored = Arrays.stream(counts(f.strings("chest"), 27, result)).sum(),
          carried = 0,
          cursor = 0;
      var actual = new ArrayList<>();
      for (String actor : actors) {
        var p = counts(players.strings(actor), 41, result);
        carried += Arrays.stream(p, 0, 40).sum();
        cursor += p[40];
        if (i >= 3 || actual.isEmpty()) actual.add(List.of(Arrays.stream(p, 0, 9).sum(), p[40]));
      }
      var ledger =
          obj(
              "material",
              "4:0",
              "before",
              CHEST.n("items"),
              "stored",
              stored,
              "carried",
              carried,
              "cursor",
              cursor,
              "ground",
              0);
      String balance = Criteria.check(binary, "conservation", Criteria.PROFILES.o("chest"), ledger);
      require(!balance.equals(OPEN), "material judge did not answer");
      result.put("conservation", balance);
      Object expected = c.a("observations").get(i);
      if (!actual.equals(expected)) result.put("server", FAIL);
      for (var k : result.keySet())
        if (FAIL.equals(result.get(k))) {
          checks.put(k, FAIL);
          if (first == null)
            first =
                obj(
                    "axes",
                    axes,
                    "script",
                    c.s("script"),
                    "trace",
                    c.a("traces").getFirst(),
                    "tick",
                    ticks[i],
                    "stage",
                    STAGES.get(i),
                    "rule",
                    k,
                    "ledger",
                    ledger,
                    "actors",
                    actors.subList(0, actual.size()),
                    "expected",
                    expected,
                    "actual",
                    actual);
        }
    }
    return obj("checks", checks, "first", first);
  }

  record Trial(Obj summary, Map<String, Obj> witnesses) {}

  Trial runCases(List<Obj> cases, String fault) throws Exception {
    var scripts = new ArrayList<>();
    for (var c : cases) scripts.add(script(c.o("axes")));
    String output = Handoffs.worker(storage, slots, obj("scripts", scripts, "fault", fault));
    var results = list(parse(output));
    require(!cases.isEmpty() && results.size() == cases.size(), "worker missed an input");
    var checks = rules();
    var seen = new LinkedHashMap<String, Obj>();
    for (int i = 0; i < results.size(); i++) {
      var c = cases.get(i);
      var result = (Obj) results.get(i);
      String key = c.s("script");
      require(key.equals(result.get("script")), "substituted script");
      var review = compare(binary, c, result.rows("frames"));
      seen.put(key, review.o("first"));
      review
          .o("checks")
          .forEach(
              (k, v) -> {
                if (FAIL.equals(v)) checks.put(k, v);
              });
    }
    var failures = seen.values().stream().filter(Objects::nonNull).toList();
    return new Trial(
        obj(
            "cases",
            cases.size(),
            "checkpoints",
            7 * cases.size(),
            "checks",
            checks,
            "failed",
            failures.size(),
            "first",
            failures.isEmpty() ? null : failures.getFirst(),
            "observations",
            digest(bytes(output))),
        seen);
  }

  Obj single(String key, String fault) throws Exception {
    return runCases(List.of(lookup.get(key)), fault).summary.o("first");
  }

  Obj reduceFault(String fault, Trial trial, Map<String, Obj> control) throws Exception {
    var first = trial.summary.o("first");
    var seen = trial.witnesses;
    var row =
        reduce(
            first.o("axes"),
            r -> {
              String k = key(r);
              if (!seen.containsKey(k)) seen.put(k, single(k, fault));
              var w = seen.get(k);
              return w != null
                  && w.s("stage").equals(first.s("stage"))
                  && w.s("rule").equals(first.s("rule"));
            });
    String k = key(row);
    if (!fault.isEmpty()) {
      if (!control.containsKey(k)) control.put(k, single(k, ""));
      require(control.get(k) == null, "control already fails");
    }
    var again = single(k, fault);
    require(again != null && again.equals(seen.get(k)), "unstable disagreement");
    int i = select(true).indexOf(row);
    return again
        .copy()
        .with("confirmed", true)
        .with("index", i)
        .with("replay", "./wl compose --case " + i + (fault.isEmpty() ? "" : " --plant " + fault));
  }

  static String calibration(String name, List<Obj> cases, Map<String, Obj> witnesses) {
    boolean any = false;
    for (var c : cases) {
      var row = c.o("axes");
      var w = witnesses.get(c.s("script"));
      boolean active =
          name.equals("loss")
              ? row.s("storage").equals("save")
              : row.s("interaction").equals("contend")
                  && (name.equals("stale") || row.n("x") == 96);
      if (!active) {
        if (w != null) return FAIL;
        continue;
      }
      any = true;
      if (w == null
          || !(name.equals("loss") ? "reopen" : "claim").equals(w.get("stage"))
          || !(name.equals("order") ? "server" : "conservation").equals(w.get("rule"))) return FAIL;
      if (name.equals("order") && !w.a("actual").equals(w.a("expected").reversed())) return FAIL;
      if (name.equals("stale") && w.o("ledger").n("cursor") != 2 * CHEST.n("items")) return FAIL;
      if (name.equals("loss"))
        for (String k : List.of("stored", "carried", "cursor"))
          if (w.o("ledger").n(k) != 0) return FAIL;
    }
    return any ? PASS : OPEN;
  }

  static Result compose(
      Path binary,
      Path slots,
      List<Obj> rows,
      String fault,
      boolean calibrate,
      boolean live,
      int jobs)
      throws Exception {
    require(
        fault.isEmpty() || !calibrate && FAULTS.contains(fault), "unknown or conflicting fault");
    require(
        !rows.isEmpty() && new HashSet<>(rows).size() == rows.size(), "need distinct scenarios");
    var full = Replay.matrix(null);
    var index = Replay.indexed(full);
    for (var c : index.values())
      require(Replay.check(binary, c).equals(PASS), "invalid game evidence");
    var keys = new ArrayList<String>();
    for (var row : rows) keys.add(key(row));
    var selected = keys.stream().map(index::get).toList();
    if (live) {
      var fresh = Replay.capture(jobs, rows);
      Replay.verify(fresh, rows);
      require(fresh.o("identity").equals(full.o("identity")), "live oracle changed");
      if (!fresh.rows("cases").equals(selected))
        return new Result(
            obj("scope", "live server repeats", "disagreement", "stored answers changed"), 1);
    }
    try (var tmp = new Temp()) {
      var storage = Handoffs.compile(tmp);
      var runner = new Composition(binary, slots, storage, index);
      var report =
          obj(
              "scope",
              "vanilla b1.7.3 chest, compatible stacks, no drops, in-memory reopen",
              "oracle",
              full.o("identity"),
              "source",
              live ? "live and pinned" : "pinned",
              "inputs",
              keys,
              "artifacts",
              obj(
                  "slots",
                  hash(slots),
                  "transfer+allowance",
                  hash(storage),
                  "chamber",
                  hash(binary),
                  "handoffs",
                  hash(HERE.resolve("bridge/Handoffs.java"))));
      var clean = runner.runCases(selected, "");
      report.put("control", clean.summary);
      if (clean.summary.n("failed") > 0) {
        clean.summary.put("reduced", runner.reduceFault("", clean, clean.witnesses));
        return new Result(report.with("verdict", FAIL), 1);
      }
      if (!calibrate && fault.isEmpty()) return new Result(report.with("verdict", PASS), 0);
      var trials = obj();
      var states = new ArrayList<>();
      for (var name : calibrate ? FAULTS : List.of(fault)) {
        var t = runner.runCases(selected, name);
        String detection = calibration(name, selected, t.witnesses);
        states.add(detection);
        t.summary.put("detection", detection);
        if (t.summary.o("first") != null)
          t.summary.put("reduced", runner.reduceFault(name, t, clean.witnesses));
        trials.put(name, t.summary);
      }
      if (!calibrate) {
        int code = trials.o(fault).n("failed") > 0 ? 1 : 2;
        return new Result(
            report
                .with("plant", fault)
                .with("experiment", trials.o(fault))
                .with("verdict", status(code)),
            code);
      }
      return new Result(
          report.with("calibration", trials).with("verdict", status(verdict(states))),
          verdict(states));
    }
  }
}
