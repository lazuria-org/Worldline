package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

class Moments extends Tool {
  static final Obj CHEST = data("chest.json"), AXES = CHEST.o("axes");

  static Set<List<?>> pairs(Obj row) {
    var keys = List.copyOf(row.keySet());
    Set<List<?>> out = new HashSet<>();
    for (int i = 0; i < keys.size(); i++)
      for (int j = i + 1; j < keys.size(); j++) {
        String a = keys.get(i), b = keys.get(j);
        out.add(List.of(a, row.get(a), b, row.get(b)));
      }
    return out;
  }

  static List<Obj> plans(Obj axes, boolean full) {
    List<Obj> rows = List.of(obj());
    for (String k : axes.keySet()) {
      var next = new ArrayList<Obj>();
      for (var row : rows) for (var value : axes.a(k)) next.add(row.copy().with(k, value));
      rows = next;
    }
    if (full || axes.size() < 2) return new ArrayList<>(rows);
    var missing = new HashSet<List<?>>();
    var cover = rows.stream().map(Moments::pairs).toList();
    cover.forEach(missing::addAll);
    List<Obj> chosen = new ArrayList<>();
    while (!missing.isEmpty()) {
      int best = 0, most = 0;
      for (int i = 0; i < rows.size(); i++) {
        int count = 0;
        for (var p : cover.get(i)) if (missing.contains(p)) count++;
        if (count > most) {
          best = i;
          most = count;
        }
      }
      chosen.add(rows.get(best));
      missing.removeAll(cover.get(best));
    }
    return chosen;
  }

  static List<Obj> select(boolean full, int sample, long seed) {
    var rows = plans(AXES, full);
    for (var r : CHEST.rows("regressions")) if (!rows.contains(r)) rows.add(r);
    var pool = plans(AXES, true);
    pool.removeAll(rows);
    int n = pool.size();
    require(sample >= 0 && sample <= n, "invalid sample count");
    if (sample == 0) return rows;
    try (var tmp = new Temp()) {
      var command = build(tmp, "questions");
      var selected = run(10, command, "sample", n, sample, seed).ok().out().lines()
          .map(Integer::parseInt).toList();
      require(selected.size() == sample && new HashSet<>(selected).size() == sample,
          "incomplete sample");
      for (int i : selected) rows.add(pool.get(i));
      return rows;
    } catch (Exception e) {
      throw new IllegalArgumentException("native sampling failed", e);
    }
  }

  static List<Obj> select(boolean full) {
    return select(full, 0, 0);
  }

  static String script(Obj row) throws IOException {
    require(row.keySet().equals(AXES.keySet()), "invalid axes");
    for (var k : AXES.keySet()) require(AXES.a(k).contains(row.get(k)), "invalid " + k);
    String actor = row.s("interaction"), reader = actor.equals("drop-link") ? "1" : "0";
    var active = new HashSet<>(List.of(actor, row.s("storage")));
    if (reader.equals("0")) active.add("connected");
    StringBuilder s =
        new StringBuilder(read(HERE.resolve("chest.script")))
            .append("ticks ")
            .append(CHEST.n("ticks"))
            .append("\ndigest-every 19\n");
    for (Object entry : CHEST.a("actions")) {
      var a = list(entry);
      if (!active.containsAll(a.subList(2, a.size()))) continue;
      var t = a.get(0) instanceof String key ? row.v(key) : a.get(0);
      var command =
          a.get(1)
              .toString()
              .replace("{actors}", actor.equals("contend") ? "0..1" : "0")
              .replace("{reader}", reader)
              .replace("{visitors}", actor.equals("contend") ? "0..1" : reader)
              .replace("{player_x}", "" + (row.n("x") - 1))
              .replace("{offset}", "" + (row.n("x") - 60));
      s.append("@ ").append(t).append(' ').append(command).append('\n');
    }
    return s.toString();
  }

  static String key(Obj row) throws IOException {
    return digest(bytes(script(row)));
  }

  static Obj plan(List<Obj> rows, List<String> mods) {
    var variants = new ArrayList<List<String>>();
    variants.add(List.of());
    if (!mods.isEmpty()) {
      require(new HashSet<>(mods).size() == 2 && !mods.contains(""), "choose two distinct mods");
      for (String m : mods) variants.add(List.of(m));
      variants.add(mods);
    }
    var seen = new HashSet<>();
    rows.forEach(r -> seen.addAll(pairs(r)));
    return obj(
        "moment",
        CHEST.s("moment"),
        "game",
        CHEST.s("game"),
        "mode",
        "plan only",
        "variants",
        variants,
        "trials",
        rows.size() * variants.size(),
        "pairs",
        seen.size(),
        "axes",
        AXES,
        "cases",
        rows,
        "actions",
        CHEST.a("actions"),
        "ticks",
        CHEST.n("ticks"));
  }

  interface Test {
    boolean accepts(Obj r) throws Exception;
  }

  static Obj reduce(Obj row, Test test) throws Exception {
    var base = obj();
    AXES.keySet().forEach(k -> base.put(k, AXES.a(k).getFirst()));
    var keys = AXES.keySet().stream().filter(k -> !base.get(k).equals(row.get(k))).toList();
    for (int count = 0; count <= keys.size(); count++)
      for (int i = 0; i < 1 << keys.size(); i++) {
        if (Integer.bitCount(i) != count) continue;
        var r = base.copy();
        for (int j = 0; j < keys.size(); j++)
          if ((i & 1 << j) != 0) r.put(keys.get(j), row.get(keys.get(j)));
        if (test.accepts(r)) return r;
      }
    throw new IllegalArgumentException("failure did not repeat");
  }
}
