package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.regex.Pattern;

/** Each simulation is repeated in reverse order. Only a stable independent oracle can pass. */
final class Tank extends Tool {
  static final Path ASK = CAPS.resolve("play/oracle/ask.sh");
  static final String RUNTIME =
      "official server b1.7.3, jar " + Twins.JAR.substring(0, 16) + ", Java 1.8.0_514-b01, ";
  static final Pattern HEADER =
      Pattern.compile(
          "[lpqmut] [0-9a-f]+ [0-9a-f]+ -?\\d+ -?\\d+ \\d+ \\d+[+-] \\d+[+-] \\d+ [0-9a-f]+");
  static final Pattern DETAIL =
      Pattern.compile(
          "(?: -?\\d+){5}|[=*] \\d+ [0-9a-f]+|\\+ (?:item|sand|lightning)(?: [0-9a-f-]+)+");
  static final Pattern ACTION = Pattern.compile("([lpqmut])(\\d*)");
  static final String[] FIELDS = {
    "action",
    "World.rand",
    "Math.random",
    "picks",
    "cave",
    "darkness",
    "rain",
    "thunder",
    "pending",
    "queue digest"
  };

  static Obj identity(String palette) throws IOException {
    require(hash(Twins.jar()).equals(Twins.JAR), "wrong game JAR");
    var driver = obj("ask.sh", hash(ASK));
    for (var f : children(ASK.getParent()))
      if (f.getFileName().toString().matches("Tank.*\\.java"))
        driver.put(f.getFileName().toString(), hash(f));
    return obj("jar", Twins.JAR, "runtime", RUNTIME + "tank of " + palette, "driver", driver);
  }

  static List<String> unpack(InputStream in, String runtime, int count) throws IOException {
    require(text(frame(in)).equals(runtime), "wrong Java runtime, palette or server");
    var results = new ArrayList<String>();
    for (int i = 0; i < count; i++) {
      var raw = frame(in);
      require(raw.length > 0, "empty game response");
      results.add(text(raw));
    }
    require(in.read() == -1, "extra game response");
    return results;
  }

  static List<String> official(Temp t, List<String> scripts, String runtime, List<String> adapter)
      throws Exception {
    Path src = t.at("questions"), dst = t.at("answers");
    try (var out = new BufferedOutputStream(Files.newOutputStream(src))) {
      for (String s : scripts) frame(out, bytes(s));
    }
    Files.deleteIfExists(dst);
    exec(t.dir, null, 240, "bash", adapter, src, dst).ok();
    try (var in = new BufferedInputStream(Files.newInputStream(dst))) {
      return unpack(in, runtime, scripts.size());
    }
  }

  static List<String> simulate(Temp t, Path binary, List<String> scripts, String palette)
      throws Exception {
    var blank = Files.writeString(t.at("break"), "zz");
    var args = cmd(binary, palette);
    int i = 0;
    for (var script : scripts)
      args.addAll(cmd(Files.writeString(t.at("input" + i++), script), blank));
    var parts = Arrays.asList(exec(t.dir, null, 240, args).ok().out().split("(?m)^\\.\n", -1));
    require(
        parts.size() == scripts.size() + 1 && parts.getLast().isEmpty(),
        "wrong simulator trace count");
    return parts.subList(0, scripts.size());
  }

  static boolean complete(String script, String trace) {
    if (!trace.endsWith("\n") || trace.contains("\r")) return false;
    var expected = new StringBuilder();
    var actual = new StringBuilder();
    var m = ACTION.matcher(script);
    while (m.find())
      expected.append(
          m.group(1).equals("t") ? "t".repeat(Integer.parseInt(m.group(2))) : m.group(1));
    for (var line : trace.lines().toList()) {
      if (HEADER.matcher(line).matches()) actual.append(line.charAt(0));
      else if (!DETAIL.matcher(line).matches()) return false;
    }
    return !expected.isEmpty() && expected.compareTo(actual) == 0;
  }

  static boolean observed(Obj probe, String trace) {
    var lines = trace.lines().toList();
    String effect = probe.s("effect");
    if (effect.startsWith("inside ")) return lines.contains(probe.s("cell"));
    if (effect.equals("snowfall"))
      return lines.stream().anyMatch(s -> s.startsWith(" ") && s.endsWith(" 78 0"));
    int x = probe.n("x"), y = probe.n("y"), b = probe.n("block");
    var pos = " " + x + " " + y + " 8 ";
    return switch (effect) {
      case "item" ->
          lines.stream().anyMatch(s -> s.startsWith("+ item ") && s.endsWith(" " + b + " 1 0"));
      case "lit ore" -> lines.contains(pos + "74 0");
      case "layer removed" -> lines.contains(pos + b + " 0") && lines.contains(pos + "0 0");
      case "fall" ->
          lines.stream().anyMatch(s -> s.startsWith("+ sand "))
              || lines.contains(" " + x + " " + (y - 1) + " 8 " + b + " 0");
      default -> throw new IllegalArgumentException("unknown observation " + effect);
    };
  }

  static Obj divergence(String expected, String actual) {
    var left = expected.lines().toList();
    var right = actual.lines().toList();
    int at = 0;
    while (at < Math.min(left.size(), right.size()) && left.get(at).equals(right.get(at))) at++;
    String a = at < left.size() ? left.get(at) : "<end>",
        b = at < right.size() ? right.get(at) : "<end>";
    int i = at;
    if (a.startsWith("+ ")) while (i < left.size() && !HEADER.matcher(left.get(i)).matches()) i++;
    else while (i > 0 && (i >= left.size() || !HEADER.matcher(left.get(i)).matches())) i--;
    var states = left.stream().limit(i + 1).filter(HEADER.asMatchPredicate()).toList();
    String field = "trace structure";
    if (HEADER.matcher(a).matches() && HEADER.matcher(b).matches()) {
      var x = a.split(" ");
      var y = b.split(" ");
      for (int k = 0; k < FIELDS.length; k++)
        if (!x[k].equals(y[k])) {
          field = FIELDS[k];
          break;
        }
    } else if (a.charAt(0) == b.charAt(0))
      field =
          Map.of('+', "arrival", ' ', "cell", '=', "cell summary", '*', "light summary")
              .getOrDefault(a.charAt(0), field);
    return obj(
        "line",
        at + 1,
        "checkpoint",
        states.size(),
        "action",
        states.isEmpty() ? null : states.getLast().substring(0, 1),
        "tick",
        states.stream().filter(s -> s.startsWith("t ")).count(),
        "field",
        field,
        "official",
        a,
        "candidate",
        b);
  }

  static void inc(Obj o, String k) {
    o.put(k, o.n(k) + 1);
  }

  static Result compare(
      Obj batch, List<String> a, List<String> b, List<String> ref, List<String> repeat) {
    var moments = batch.rows("moments");
    boolean live = ref != null;
    var inputs = live ? List.of(a, b, ref, repeat) : List.of(a, b);
    require(
        !moments.isEmpty() && inputs.stream().allMatch(v -> v.size() == moments.size()),
        "incomplete Moment batch");
    var groups = obj();
    var missing = obj();
    var results = new ArrayList<>();
    for (var k : batch.o("groups").keySet())
      groups.put(k, obj("questions", 0, "matched", 0, "repeatable", 0, "effects", obj()));
    var issues = new ArrayList<Obj>();
    var states = new ArrayList<>();
    for (int i = 0; i < moments.size(); i++) {
      var m = moments.get(i);
      var g = groups.o(m.s("group"));
      inc(g, "questions");
      for (var p : m.rows("probes")) g.o("effects").putIfAbsent(p.s("effect"), 0);
      String candidate = a.get(i);
      var row =
          obj("index", m.n("index"), "key", m.s("key"), "candidate", digest(bytes(candidate)));
      if (live) row.put("official", digest(bytes(ref.get(i))));
      results.add(row);
      int j = i;
      var problem = obj("moment", m);
      String state = OPEN, reason;
      if (!inputs.stream().allMatch(v -> complete(m.s("script"), v.get(j))))
        reason = "missing or malformed checkpoints";
      else if (live && !ref.get(i).equals(repeat.get(i))) reason = "official repeats differ";
      else if (!candidate.equals(b.get(i))) {
        state = FAIL;
        reason = "simulator depends on replay order";
      } else {
        inc(g, "repeatable");
        if (!live || candidate.equals(ref.get(i))) {
          if (live) inc(g, "matched");
          for (var p : m.rows("probes"))
            if (observed(p, candidate)) inc(g.o("effects"), p.s("effect"));
          continue;
        }
        state = FAIL;
        reason = "trace differs";
        problem.putAll(divergence(ref.get(i), candidate));
      }
      row.put("issue", reason);
      states.add(state);
      issues.add(problem.with("verdict", state).with("reason", reason));
    }
    for (var k : groups.keySet()) {
      var effects = groups.o(k).o("effects");
      var absent = effects.keySet().stream().filter(e -> effects.n(e) == 0).toList();
      if (!absent.isEmpty()) missing.put(k, absent);
    }
    states.add(live && missing.isEmpty() ? PASS : OPEN);
    int code = verdict(states);
    var report =
        obj(
            "scope",
            batch.s("scope"),
            "graph",
            batch.s("graph"),
            "batch",
            batch.s("key"),
            "questions",
            moments.size(),
            "groups",
            groups,
            "outside",
            batch.a("outside").size(),
            "unobserved",
            missing,
            "issues",
            issues.size(),
            "traces",
            results,
            "oracle_runs",
            live ? 2 : 0,
            "verdict",
            status(code));
    if (!issues.isEmpty())
      report.put(
          "first",
          issues.stream()
              .filter(p -> FAIL.equals(p.get("verdict")))
              .findFirst()
              .orElse(issues.getFirst()));
    return new Result(report, code);
  }

  static String sources(Obj scanned) throws IOException {
    var current = obj();
    for (var d : children(CAPS))
      for (String file : List.of("capsule.h", d.getFileName() + ".c"))
        if (Files.isRegularFile(d.resolve(file)))
          current.put(CAPS.relativize(d.resolve(file)).toString(), hash(d.resolve(file)));
    require(current.entrySet().containsAll(scanned.entrySet()), "source changed since discovery");
    return fingerprint(current);
  }

  static Result replay(Obj batch, boolean live, Obj scanned) throws Exception {
    String palette = batch.s("palette"), revision = sources(scanned);
    var scripts = batch.rows("moments").stream().map(m -> m.s("script")).toList();
    try (var t = new Temp()) {
      var binary = build(t, "tank");
      var a = simulate(t, binary, scripts, palette);
      var b = simulate(t, binary, scripts.reversed(), palette).reversed();
      Obj oracle = null;
      List<String> ref = null, repeat = null;
      if (live) {
        oracle = identity(palette);
        ref = official(t, scripts, oracle.s("runtime"), cmd(ASK));
        repeat = official(t, scripts.reversed(), oracle.s("runtime"), cmd(ASK)).reversed();
        require(oracle.equals(identity(palette)), "oracle changed during replay");
      }
      require(
          revision.equals(sources(scanned)) && palette.equals(WorldMoments.palette()),
          "sources or palette changed");
      var r = compare(batch, a, b, ref, repeat);
      r.data().with("binary", hash(binary)).with("sources", revision).with("oracle", oracle);
      return r;
    }
  }
}
