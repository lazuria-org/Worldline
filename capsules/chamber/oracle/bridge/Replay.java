package wl;

import static wl.Moments.*;

import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.concurrent.Callable;

final class Replay extends Tool {
  static final Path PIN = HERE.resolve("chest.evidence.json");

  static int count(String stack) {
    if (stack.equals("-")) return 0;
    String[] p = stack.split(":", -1);
    require(p.length == 3 && p[0].equals("4") && p[2].equals("0"), "unexpected stack");
    int n = Integer.parseInt(p[1]);
    require(n >= 1 && n <= 64, "invalid count");
    return n;
  }

  static List<Object> readTrace(byte[] trace, Obj row) throws IOException {
    Twins.verifyTrace(trace, script(row));
    var players = new HashMap<String, Obj>();
    var actions = new HashSet<String>();
    int tick = 0;
    for (var line : text(trace).lines().toList()) {
      var p = line.split(" +");
      if (line.startsWith("t ")) require(++tick == Integer.parseInt(p[1]), "missing tick");
      if (line.startsWith("i ")) actions.add(tick + " " + line.substring(2));
      if (line.startsWith("p ") && p[3].equals("play")) {
        var o = obj();
        for (var field : p)
          if (field.contains("=")) {
            var parts = field.split("=", 2);
            o.put(parts[0], parts[1]);
          }
        require(players.put(tick + "/" + p[1], o) == null, "duplicate observation");
      }
    }
    int reader = row.s("interaction").equals("drop-link") ? 1 : 0;
    var viewers = row.s("interaction").equals("contend") ? List.of(0, 1) : List.of(reader);
    int win = reader == 1 ? 1 : 2;
    var need =
        new HashSet<>(
            List.of(
                "14 set " + row.n("x") + " 101 25 54 0 1",
                "30 click 0 w1 54 0 0 1",
                row.n("deposit") + " click 0 w1 0 0 0 1",
                "69 click " + reader + " w" + win + " 0 0 0 1"));
    if (reader == 1) need.addAll(List.of("35 eof 0 1", "39 login 1 actor 1 1"));
    if (row.s("storage").equals("save")) need.add("50 chat " + reader + " /save-all 1");
    for (int i : viewers)
      need.addAll(
          List.of(
              "60 click " + i + " w" + win + " 0 0 0 1",
              "65 click " + i + " w" + win + " 54 0 0 1"));
    require(tick == CHEST.n("ticks") && actions.containsAll(need), "incomplete actions");
    var values = new ArrayList<>();
    for (int at : List.of(29, 30, row.n("deposit"), 59, 60, 65, 69)) {
      var point = new ArrayList<>();
      for (int actor : values.size() < 3 ? List.of(0) : viewers) {
        var p = players.get(at + "/" + actor);
        String[] hot = p.s("hot").split(",", -1);
        require(
            hot.length == 9 && !p.s("cwin").equals("0") && p.s("win").startsWith(p.s("cwin") + ":"),
            "missing window");
        point.add(List.of(Arrays.stream(hot).mapToInt(Replay::count).sum(), count(p.s("cursor"))));
      }
      values.add(point);
    }
    return values;
  }

  static Obj suite(Obj identity, List<Obj> cases) {
    return obj(
        "schema",
        1,
        "game",
        CHEST.s("game"),
        "variant",
        CHEST.s("variant"),
        "identity",
        identity,
        "cases",
        cases);
  }

  static Obj capture(int jobs, List<Obj> rows) throws Exception {
    var twins = new Twins();
    var tasks = new ArrayList<Callable<byte[]>>();
    for (var row : rows) {
      var script = script(row);
      for (boolean mapped : List.of(false, true, false, true))
        tasks.add(() -> twins.trace(script, mapped));
    }
    var runs = Twins.parallel(jobs, tasks);
    var cases = new ArrayList<Obj>();
    for (int i = 0; i < rows.size(); i++)
      cases.add(receipt(rows.get(i), runs.subList(i * 4, i * 4 + 4)));
    require(twins.identity.equals(twins.identify()), "driver changed during capture");
    return suite(twins.identity, cases);
  }

  static Obj receipt(Obj row, List<byte[]> runs) throws IOException {
    var hashes = runs.stream().map(Tool::digest).toList();
    require(
        runs.size() == 4 && new HashSet<>(hashes).size() == 1,
        "twins or repeats disagree for " + row + ": " + hashes);
    return obj(
        "axes",
        row,
        "script",
        key(row),
        "traces",
        hashes,
        "observations",
        readTrace(runs.getFirst(), row));
  }

  static void scope(Obj d) {
    require(
        d.n("schema") == 1 && "b1.7.3".equals(d.s("game")) && "vanilla".equals(d.s("variant")),
        "wrong scope");
  }

  static void validate(Obj c) {
    var points = c.a("observations");
    require(points.size() == 7, "seven observations required");
    for (int i = 0; i < 7; i++) {
      var point = list(points.get(i));
      require(
          point.size() == (i >= 3 && c.o("axes").s("interaction").equals("contend") ? 2 : 1),
          "missing actor");
      for (Object pair : point)
        require(
            list(pair).size() == 2
                && list(pair).stream().allMatch(v -> num(v) >= 0 && num(v) <= 64),
            "invalid checkpoint");
    }
  }

  static void verify(Obj d, List<Obj> rows) throws Exception {
    scope(d);
    var id = d.o("identity");
    require(
        id.s("jar").equals(Twins.JAR)
            && id.s("official").matches("official server b1\\.7\\.3, Java .* [a-f0-9]{64}")
            && id.s("mapped").matches("[a-f0-9]{64}")
            && d.rows("cases").stream().map(c -> c.o("axes")).toList().equals(rows),
        "wrong evidence scope");
    for (var c : d.rows("cases")) {
      var hashes = c.strings("traces");
      require(
          c.s("script").equals(key(c.o("axes")))
              && hashes.size() == 4
              && new HashSet<>(hashes).size() == 1
              && hashes.getFirst().matches("[a-f0-9]{64}"),
          "missing or conflicting reference");
      validate(c);
    }
  }

  static String check(Path binary, Obj c) throws Exception {
    var p = c.a("observations");
    int n = CHEST.n("items");
    var empty = List.of(0, 0);
    if (!p.get(0).equals(List.of(List.of(n, 0)))
        || !p.get(1).equals(List.of(List.of(0, n)))
        || !p.get(2).equals(List.of(empty))
        || !p.get(3).equals(Collections.nCopies(list(p.get(3)).size(), empty))) return FAIL;
    var claim = list(p.get(4));
    int picked = 0;
    var returned = new ArrayList<>();
    var moved = balance(binary, n, claim);
    if (!PASS.equals(moved)) return moved;
    for (var pair : claim) {
      if (pair.equals(List.of(0, n))) picked++;
      else if (!pair.equals(empty)) return FAIL;
      returned.add(List.of(list(pair).get(1), 0));
    }
    if (picked != 1 || !p.get(5).equals(returned) || !p.get(6).equals(returned)) return FAIL;
    return balance(binary, n, list(p.get(6)));
  }

  static String balance(Path binary, int n, List<Object> point) throws Exception {
    long held = 0, cursor = 0;
    for (var pair : point) {
      held += num(list(pair).getFirst());
      cursor += num(list(pair).getLast());
    }
    return Criteria.balance(binary, n, 0, 0, 0, held, cursor, 0);
  }

  static Map<String, Obj> indexed(Obj d) {
    Map<String, Obj> out = new LinkedHashMap<>();
    for (var c : d.rows("cases")) require(out.put(c.s("script"), c) == null, "duplicate script");
    return out;
  }

  static Obj matrix(Obj extra) throws Exception {
    var ref = load(PIN);
    verify(ref, select(false));
    var more = extra == null ? data("matrix.evidence.json") : extra;
    scope(more);
    require(ref.o("identity").equals(more.o("identity")), "incompatible matrix");
    var map = indexed(more);
    if (extra == null)
      for (var c : ref.rows("cases")) require(map.put(c.s("script"), c) == null, "repeated case");
    var rows = select(true);
    var ordered = new ArrayList<Obj>();
    require(map.size() == rows.size(), "incomplete matrix");
    for (var row : rows) ordered.add(map.get(key(row)));
    var answer = suite(ref.o("identity"), ordered);
    verify(answer, rows);
    return answer;
  }

  static Result replay(Path binary, Obj candidate, List<Obj> rows) throws Exception {
    var saved = load(PIN);
    verify(saved, select(false));
    if (candidate != null) {
      verify(candidate, rows);
      require(saved.o("identity").equals(candidate.o("identity")), "oracle identity changed");
    }
    var ref = indexed(saved);
    var cases = indexed(candidate == null ? saved : candidate);
    require(cases.keySet().containsAll(ref.keySet()), "missing regression");
    var results = new ArrayList<String>();
    for (var c : cases.values())
      results.add(!ref.getOrDefault(c.s("script"), c).equals(c) ? FAIL : check(binary, c));
    return new Result(
        obj(
            "scope",
            "seven server checkpoints per case, vanilla b1.7.3",
            "mode",
            candidate == null ? "pinned" : "live",
            "pinned",
            ref.size(),
            "new",
            cases.size() - ref.size(),
            "results",
            results),
        verdict(results));
  }

  static Result evaluate(Path binary, Obj candidate, Obj full) throws Exception {
    var saved = load(PIN);
    verify(saved, select(false));
    if (full != null) {
      var checked = replay(binary, full, select(true));
      if (checked.code() != 0) return checked;
      saved = full;
    }
    scope(candidate);
    var ref = indexed(saved);
    var cases = indexed(candidate);
    require(cases.keySet().equals(ref.keySet()), "incomplete candidate");
    var results = obj();
    for (var key : ref.keySet()) {
      var observed = cases.get(key);
      require(observed.o("axes").equals(ref.get(key).o("axes")), "wrong scenario");
      validate(observed);
      results.put(
          key,
          observed.a("observations").equals(ref.get(key).a("observations"))
              ? check(binary, observed)
              : FAIL);
    }
    return new Result(
        obj("scope", "candidate checkpoints only", "results", results), verdict(results.values()));
  }

  static boolean triggered(Obj row) {
    return row.s("interaction").equals("contend") && row.n("x") % 16 == 0;
  }

  static boolean detects(Path binary, Obj c) throws Exception {
    var altered = (Obj) parse(json(c));
    list(list(altered.a("observations").get(4)).get(1)).set(1, CHEST.n("items"));
    return FAIL.equals(check(binary, altered));
  }

  static Result regression(Path binary) throws Exception {
    var saved = load(PIN);
    verify(saved, select(false));
    var result = obj("fault", "planted duplicate credit", "rejected", false);
    for (var c : saved.rows("cases")) {
      require(check(binary, c).equals(PASS), "reference fails");
      if (!triggered(c.o("axes")) || !detects(binary, c)) continue;
      var small = reduce(c.o("axes"), Replay::triggered);
      var reduced = indexed(saved).get(key(small));
      boolean ok =
          reduced != null && check(binary, reduced).equals(PASS) && detects(binary, reduced);
      return new Result(
          result
              .with("rejected", true)
              .with("witness", c.o("axes"))
              .with("trace", c.a("traces").getFirst())
              .with("reduced_trigger", small)
              .with("reduced_trigger_confirmed", ok)
              .with("reduced_trace", reduced == null ? null : reduced.a("traces").getFirst()),
          ok ? 0 : 2);
    }
    return new Result(result, 1);
  }

  static Result coverage(Obj evidence) throws Exception {
    var profile = Criteria.PROFILES.o("chest");
    var states = obj();
    var counts = obj();
    Criteria.assign(profile).forEach(k -> states.put(k, OPEN));
    var interior = new HashMap<Obj, Object>();
    for (var c : evidence.rows("cases"))
      if (c.o("axes").n("x") == 94) interior.put(c.o("axes"), c.v("observations"));
    for (var c : evidence.rows("cases")) {
      var row = c.o("axes");
      var observations = obj("determinism", obj("runs", c.a("traces")));
      if (row.s("interaction").equals("contend"))
        observations.put(
            "concurrency",
            obj(
                "accepted",
                list(c.a("observations").get(4)).stream().map(x -> list(x).get(1)).toList(),
                "available",
                CHEST.n("items")));
      if (row.n("x") != 94 && interior.containsKey(row.copy().with("x", 94)))
        observations.put(
            "boundaries",
            obj("interior", interior.get(row.copy().with("x", 94)), "edge", c.a("observations")));
      for (String k : observations.keySet()) {
        var status = Criteria.check(null, k, profile, observations.get(k));
        states.put(k, status(verdict(List.of(counts.containsKey(k) ? states.s(k) : PASS, status))));
        counts.put(k, (int) counts.getOrDefault(k, 0) + 1);
      }
    }
    return new Result(obj("criteria", states, "lockstep", counts), verdict(states.values()));
  }

  static Result combined(Path binary, Path slots, Obj extra) throws Exception {
    var evidence = matrix(extra);
    var result = replay(binary, evidence, select(true));
    if (result.code() != 0) return result;
    var coverage = coverage(evidence).data();
    var states = coverage.o("criteria");
    var counts = coverage.o("lockstep");
    var wire = Session.judge(binary, slots, false);
    wire.data().o("criteria").forEach((k, v) -> states.replace(k, OPEN, v));
    return new Result(
        obj(
            "scope",
            "b1.7.3 chest experiments only",
            "criteria",
            states,
            "lockstep",
            counts,
            "wire",
            wire.data()),
        wire.code() != 0 ? wire.code() : verdict(states.values()));
  }
}
