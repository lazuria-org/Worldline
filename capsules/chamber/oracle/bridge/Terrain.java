package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

final class Terrain extends Tool {
  static final long SEED = 17320110707L;
  static Obj plan(boolean full) {
    int side = full ? 25 : 3;
    return obj("seed", SEED, "side", side, "chunks", side * side);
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

  static Result check(boolean full, boolean live) throws Exception {
    int side = plan(full).n("side");
    var keys = square(-side / 2, -side / 2, side);
    var scripts = keys.stream().map(k -> SEED + " " + k.x + " " + k.z).toList();
    try (var t = new Temp()) {
      var r = Tank.probe(t, "terrain", scripts, live);
      r.data().with("scope", "official pre-growth terrain only").with("seed", SEED);
      return r;
    }
  }
}
