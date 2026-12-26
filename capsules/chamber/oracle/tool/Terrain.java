package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

final class Terrain extends Tool {
  static final long SEED = 17320110707L;
  static final Path STAGE = CAPS.resolve("ground/oracle/stage.sh");
  static final String ID = Tank.RUNTIME + "stage terrain";

  static Obj plan(boolean full) {
    int side = full ? 25 : 3;
    return obj("seed", SEED, "side", side, "tile", full ? 5 : 1, "chunks", side * side);
  }

  record Chunk(int x, int z) {}

  static List<Chunk> square(int x, int z, int n) {
    var out = new ArrayList<Chunk>();
    for (int i = x; i < x + n; i++) for (int j = z; j < z + n; j++) out.add(new Chunk(i, j));
    return out;
  }

  static Map<Chunk, String> chunks(List<String> lines, List<Chunk> keys) {
    require(lines.size() == keys.size(), "incomplete terrain output");
    var out = new LinkedHashMap<Chunk, String>();
    for (int i = 0; i < keys.size(); i++) {
      var parts = lines.get(i).split("\\s+");
      var key = keys.get(i);
      require(
          parts.length == 4
              && parts[0].equals("h")
              && Integer.parseInt(parts[1]) == key.x
              && Integer.parseInt(parts[2]) == key.z
              && parts[3].matches("[a-f0-9]{16}"),
          "wrong chunk coordinate, order or hash");
      out.put(key, parts[3]);
    }
    return out;
  }

  static Map<Chunk, String> sample(Path program, int x, int z, int n) throws Exception {
    return chunks(run(45, program, SEED, x, z, n).ok().out().lines().toList(), square(x, z, n));
  }

  static Map<Chunk, String> oracle(Temp t, List<Chunk> keys) throws Exception {
    var scripts = keys.stream().map(k -> SEED + " " + k.x + " " + k.z).toList();
    var values = Tank.official(t, scripts, ID, cmd(STAGE, "terrain"));
    var result = new LinkedHashMap<Chunk, String>();
    for (int i = 0; i < keys.size(); i++) {
      require(values.get(i).matches("[a-f0-9]{16}"), "malformed game hash");
      result.put(keys.get(i), values.get(i));
    }
    return result;
  }

  static Obj compare(Map<Chunk, String> ref, Map<Chunk, String> other) {
    if (ref.isEmpty() || !ref.keySet().equals(other.keySet()))
      return obj("verdict", OPEN, "reason", "missing or unexpected coordinates");
    var diff = ref.keySet().stream().filter(k -> !ref.get(k).equals(other.get(k))).toList();
    var report =
        obj(
            "verdict",
            diff.isEmpty() ? PASS : FAIL,
            "matched",
            ref.size() - diff.size(),
            "compared",
            ref.size(),
            "different",
            diff.size());
    if (!diff.isEmpty()) {
      var k = diff.getFirst();
      report.put(
          "first", obj("chunk", List.of(k.x, k.z), "expected", ref.get(k), "actual", other.get(k)));
    }
    return report;
  }

  static Obj fixtures(Path program) throws Exception {
    var dir = CAPS.resolve("terrain");
    var judge = dir.resolve("judge.sh");
    var lines = run(30, "bash", judge, program, dir).ok().out().lines().toList();
    for (String line : lines) if (line.startsWith("x ")) return obj("verdict", FAIL, "first", line);
    var examples = List.of("chunks/square", "chunks/far");
    for (var example : examples)
      if (lines.stream().noneMatch(s -> s.startsWith("+ " + example + " ")))
        return obj("verdict", OPEN, "reason", "terrain judge did not exercise both fixtures");
    return obj("verdict", PASS, "judge", hash(judge), "examples", examples);
  }

  static Obj identity() throws IOException {
    require(hash(Twins.jar()).equals(Twins.JAR), "wrong game JAR");
    return obj(
        "jar",
        Twins.JAR,
        "stage",
        hash(STAGE),
        "driver",
        hash(STAGE.resolveSibling("GameStages.java")),
        "runtime",
        ID);
  }

  static Result check(Path program, boolean full, boolean live) throws Exception {
    var plan = plan(full);
    int side = plan.n("side"), tile = plan.n("tile"), origin = -side / 2;
    var keys = square(origin, origin, side);
    var whole = sample(program, origin, origin, side);
    var parts = new HashMap<Chunk, String>();
    for (var k : square(0, 0, side / tile).reversed())
      parts.putAll(sample(program, origin + k.x * tile, origin + k.z * tile, tile));
    var checks = obj("fixtures", fixtures(program), "partition", compare(whole, parts));
    var report =
        obj(
            "scope",
            "pre-growth chunk hashes only",
            "seed",
            SEED,
            "side",
            side,
            "tile",
            tile,
            "checks",
            checks,
            "binary",
            hash(program),
            "source",
            "one square vs fresh processes in reverse tile order");
    if (live)
      try (var t = new Temp()) {
        var who = identity();
        var a = oracle(t, keys);
        var b = oracle(t, keys.reversed());
        require(identity().equals(who) && a.equals(b), "inconsistent terrain repeats");
        checks.put("official", compare(a, whole));
        report.put("oracle", who.with("repeats", 2));
      }
    int code = verdict(checks.keySet().stream().map(k -> checks.o(k).s("verdict")).toList());
    return new Result(report.with("verdict", status(code)), code);
  }
}
