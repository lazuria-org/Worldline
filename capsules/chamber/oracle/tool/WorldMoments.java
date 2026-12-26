package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.regex.Pattern;

/** Questions only. A pair is eligible only when both sides use the configured resource. */
final class WorldMoments extends Tool {
  final Obj rules = data("world_moments.json"), groups = obj(), plan;
  final List<Obj> moments = new ArrayList<>();
  final Map<Integer, Integer> slots = new HashMap<>();
  final String palette;
  final boolean full;

  static String palette() throws IOException {
    var m =
        Pattern.compile("(?m)^#define PALETTE \"([0-9: ]+)\"$")
            .matcher(read(CAPS.resolve("play/judge.c")));
    require(m.find(), "missing palette");
    String p = m.group(1);
    require(!m.find() && p.matches("\\d+:\\d+( \\d+:\\d+)*"), "ambiguous palette");
    return p;
  }

  WorldMoments(Obj plan, boolean full) throws IOException {
    this.plan = plan;
    this.full = full;
    this.palette = palette();
    for (var pair : palette.split(" ")) {
      var p = pair.split(":");
      int id = Integer.parseInt(p[0]), n = Integer.parseInt(p[1]);
      require(
          id <= 255 && n >= 1 && n <= 16 && slots.put(id, slots.size()) == null, "invalid palette");
    }
  }

  int slot(int id) {
    return Objects.requireNonNull(slots.get(id), "unknown block " + id);
  }

  List<String> links(String a, String b) {
    var edges = plan.o("interactions");
    return edges.keySet().stream()
        .filter(
            k ->
                edges.o(k).s("resource").equals(rules.s("resource"))
                    && edges.o(k).a("order").containsAll(List.of(a, b)))
        .toList();
  }

  boolean calls(String owner, String callee, String method) {
    return plan.o("discovery").rows("calls").stream()
        .anyMatch(
            c ->
                c.s("at").startsWith(owner + "/")
                    && c.s("capsule").equals(callee)
                    && c.s("function").equals(method));
  }

  void experiments() {
    var facts = plan.o("discovery");
    require(
        facts.o("errors").isEmpty()
            && plan.s("variant").equals("vanilla")
            && plan.s("game").equals(rules.s("game")),
        "need complete vanilla C scan");
    var features = rules.o("actors");
    var active = new TreeSet<String>();
    if (facts.o("resources").containsKey(rules.s("resource")))
      for (var p : facts.o("resources").rows(rules.s("resource")))
        if (p.s("access").equals("writes") && features.containsKey(p.s("capsule")))
          active.add(p.s("capsule"));
    for (var a : active) {
      var targets = new ArrayList<String>();
      for (var b : features.o(a).strings("partners")) targets.addAll(links(a, b));
      add(List.of(a), targets, rules.o("axes"));
    }
    for (var a : active)
      for (var b : active.tailSet(a, false))
        add(
            List.of(a, b),
            links(a, b),
            rules.o("axes").copy().with("order", List.of("forward", "reverse")));
    if (calls("day", "snow", "snow_lies_on"))
      add(List.of("snowfall"), links("day", "snow"), rules.o("weather"));
    if (calls("play", "cells", "world_set"))
      add(List.of("boundary"), links("play", "cells"), rules.o("edges"));
  }

  static String point(int[] p) {
    return p[0] + " " + p[1] + " " + p[2];
  }

  String boundary(Obj row, List<Obj> probes) {
    String face = row.s("face"), op = row.s("action");
    int i = "xyz".indexOf(face.charAt(0));
    boolean low = face.endsWith("-");
    int[] p = {8, 62, 8};
    p[i] = i == 1 ? (low ? 0 : 127) : (low ? -32 : 47);
    String at = point(p);
    p[i] += low ? -1 : 1;
    var points = cmd(at, point(p));
    if (row.s("order").equals("outside first")) Collections.reverse(points);
    String setup =
        switch (op) {
          case "m", "u" -> "f" + at + " 0 0 0 " + slot(op.equals("m") ? 35 : 73) + " 0";
          default -> "";
        };
    String suffix =
        Map.of("p", " " + slot(1) + " 0", "q", " " + slot(1), "m", " 5", "u", "").get(op);
    String change = Map.of("m", "35 5", "u", "74 0").getOrDefault(op, "1 0");
    probes.add(obj("effect", "inside " + op, "cell", " " + at + " " + change));
    return "w1 1" + setup + "l" + op + points.getFirst() + suffix + op + points.getLast() + suffix;
  }

  String render(List<String> actors, Obj row, List<Obj> probes) {
    if (actors.equals(List.of("boundary"))) return boundary(row, probes);
    int x = row.n("x");
    String start = "w" + row.n("seed") + " 1";
    if (actors.equals(List.of("snowfall"))) {
      probes.add(obj("effect", "snowfall"));
      return start
          + "y6000 "
          + row.n("raining")
          + " 200 0 200f-32 0 -32 79 60 79 "
          + slot(1)
          + " 0la"
          + x
          + " 61 8t"
          + row.n("ticks");
    }
    int y = row.n("height");
    var text =
        new StringBuilder(
            start
                + "f-32 0 -32 79 "
                + (y - 2)
                + " 79 "
                + slot(1)
                + " 0f"
                + x
                + " "
                + (y - 1)
                + " 8 "
                + (actors.size() - 1)
                + " 0 0 "
                + slot(3)
                + " 0l");
    var actions = new ArrayList<String>();
    for (String name : actors) {
      var f = rules.o("actors").o(name);
      int block = f.n("block");
      text.append("p" + x + " " + y + " 8 " + slot(block) + " 0");
      actions.add(
          switch (f.s("trigger")) {
            case "use" -> "u" + x + " " + y + " 8";
            case "remove support" -> "p" + x + " " + (y - 1) + " 8 " + slot(0) + " 0";
            default -> throw new IllegalArgumentException("unknown block action");
          });
      probes.add(obj("effect", f.s("effect"), "x", x++, "y", y, "block", block));
    }
    if (row.n("wait") != 0) text.append("t" + row.n("wait"));
    if ("reverse".equals(row.get("order"))) Collections.reverse(actions);
    return text + String.join("", actions) + "t4";
  }

  void add(List<String> actors, List<String> edges, Obj axes) {
    if (edges.isEmpty()) return;
    var name = String.join("+", actors);
    var pilot = Moments.plans(axes, false);
    var rows = new LinkedHashSet<>(pilot);
    if (full) rows.addAll(Moments.plans(axes, true));
    groups.put(name, obj("interactions", edges, "axes", axes));
    for (var row : rows) {
      var probes = new ArrayList<Obj>();
      var script = render(actors, row, probes);
      moments.add(
          obj(
              "group",
              name,
              "axes",
              row,
              "script",
              script,
              "probes",
              probes,
              "phase",
              pilot.contains(row) ? "pilot" : "reserve"));
    }
  }

  static Obj generate(Obj plan, boolean full, Integer index) throws IOException {
    var gen = new WorldMoments(plan, full || index != null);
    gen.experiments();
    var groups = gen.groups;
    var moments = gen.moments;
    require(!moments.isEmpty(), "no supported world interaction");
    moments.sort(Comparator.comparing(m -> m.s("phase")));
    int i = 0;
    for (var m : moments)
      m.with("index", i++)
          .with("key", fingerprint(List.of(plan.s("key"), gen.palette, m.s("script"))));
    if (index != null) {
      var m = moments.get(index);
      moments.clear();
      moments.add(m);
      groups.keySet().retainAll(List.of(m.s("group")));
    }
    var outside = new TreeSet<>(plan.o("interactions").keySet());
    groups.keySet().forEach(k -> outside.removeAll(groups.o(k).strings("interactions")));
    var batch =
        obj(
            "scope",
            "vanilla tank traces only",
            "graph",
            plan.s("key"),
            "game",
            plan.s("game"),
            "palette",
            gen.palette,
            "groups",
            groups,
            "questions",
            moments.size(),
            "moments",
            moments,
            "outside",
            List.copyOf(outside));
    return batch.with("key", fingerprint(batch));
  }

  static void export(Obj batch, Path dir) throws IOException {
    Files.createDirectory(dir);
    for (var m : batch.rows("moments"))
      Files.writeString(
          dir.resolve("%05d".formatted(m.n("index"))),
          m.s("script"),
          StandardOpenOption.CREATE_NEW);
  }
}
