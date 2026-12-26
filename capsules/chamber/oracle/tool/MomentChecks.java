package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

final class MomentChecks extends Checks {
  MomentChecks(Path binary, Path slots) {
    super(binary, slots);
  }

  Result compose(List<Obj> rows, String fault, boolean calibrate) throws Exception {
    return Composition.compose(binary, slots, rows, fault, calibrate, false, 4);
  }

  void handoffs() throws Exception {
    var trial = compose(Moments.select(false), "", true);
    eq(trial.code(), 0);
    eq(trial.data().o("control").o("checks"), Composition.rules());
    eq(trial.data().o("control").n("checkpoints"), 70);
    var faults = trial.data().o("calibration");
    eq(faults.keySet(), Set.of("order", "loss", "stale"));
    for (var k : faults.keySet()) {
      var w = faults.o(k).o("reduced");
      eq(w.n("tick"), k.equals("loss") ? 59 : 60);
      eq(w.get("rule"), k.equals("order") ? "server" : "conservation");
      yes(w.b("confirmed"));
    }
    var order = faults.o("order");
    var first = order.o("reduced");
    eq(first.o("axes"), obj("deposit", 32, "x", 96, "storage", "reopen", "interaction", "contend"));
    eq(first.a("expected"), List.of(List.of(0, 5), List.of(0, 0)));
    eq(first.a("actual"), first.a("expected").reversed());
    eq(first.s("replay"), "./wl compose --case 13 --plant order");
    eq(order.o("checks").s("conservation"), PASS);
    eq(order.o("checks").s("server"), FAIL);
    var cases = Replay.matrix(null).rows("cases");
    var witnesses = new HashMap<String, Obj>();
    eq(Composition.calibration("order", cases, witnesses), FAIL);
    for (var c : cases)
      if (c.o("axes").n("x") == 96 && c.o("axes").s("interaction").equals("contend"))
        witnesses.put(c.s("script"), first.copy());
    eq(Composition.calibration("order", cases, witnesses), PASS);
    witnesses.put(cases.getFirst().s("script"), obj("rule", "server"));
    eq(Composition.calibration("order", cases, witnesses), FAIL);
    witnesses.remove(cases.getFirst().s("script"));
    witnesses.get(cases.get(13).s("script")).put("rule", "conservation");
    eq(Composition.calibration("order", cases, witnesses), FAIL);
    var c = cases.getFirst();
    var frames = new ArrayList<Obj>();
    int[] times = {29, 30, 32, 59, 60, 65, 69}, positions = {27, 67, 0, 0, 67, 27, 27};
    for (int i = 0; i < 7; i++) {
      var row = new ArrayList<>(Collections.nCopies(68, "-"));
      row.set(positions[i], "4:5:0");
      frames.add(
          obj(
              "tick",
              times[i],
              "chest",
              row.subList(0, 27),
              "players",
              obj("0", row.subList(27, 68))));
    }
    eq(Composition.compare(binary, c, frames).get("first"), null);
    rejects(() -> Composition.compare(binary, c, frames.subList(0, 6)));
    rejects(() -> Composition.compare(binary, c, frames.reversed()));
    rejects(() -> Composition.compare(binary, c, List.of()));
    var missing = new ArrayList<>(frames);
    missing.set(0, obj("tick", 29, "players", obj()));
    rejects(() -> Composition.compare(binary, c, missing));
    var chest = frames.get(2).a("chest");
    Collections.swap(chest, 0, 1);
    var moved = Composition.compare(binary, c, frames);
    eq(moved.o("checks"), Composition.rules().with("layout", FAIL));
    eq(moved.o("first").n("tick"), 32);
    chest.set(0, "4:5:1");
    chest.set(1, "-");
    eq(Composition.compare(binary, c, frames).o("checks").get("layout"), FAIL);
    var row = Moments.select(true).getFirst();
    eq(compose(List.of(row), "order", false).code(), 2);
    var alarm = compose(Moments.select(false), "order", false);
    eq(alarm.code(), 1);
    eq(alarm.data().o("experiment").o("first").o("axes").n("deposit"), 31);
    rejects(() -> compose(List.of(row, row), "", false));
    rejects(() -> compose(List.of(), "", false));
  }

  static Obj graph(String a, String b) {
    var names = List.of(a, b);
    var points = names.stream().map(n -> obj("capsule", n, "access", "writes")).toList();
    return obj(
        "key",
        "test",
        "game",
        "b1.7.3",
        "variant",
        "vanilla",
        "discovery",
        obj("errors", obj(), "calls", new ArrayList<>(), "resources", obj("c.cells.world", points)),
        "interactions",
        obj("test", obj("resource", "c.cells.world", "order", names)));
  }

  static Set<Object> pairs(Obj batch) {
    return covered(batch.rows("moments").stream().map(m -> m.o("axes")).toList());
  }

  static void generation() throws Exception {
    var p = graph("flower", "sand");
    var small = WorldMoments.generate(p, false, null);
    var full = WorldMoments.generate(p, true, null);
    int n = small.n("questions");
    yes(n < full.n("questions"));
    eq(full.a("moments").subList(0, n), small.a("moments"));
    eq(
        full.rows("moments").stream().map(m -> m.s("script")).distinct().count(),
        (long) full.n("questions"));
    eq(pairs(small), pairs(full));
    eq(WorldMoments.generate(p, false, n).a("moments"), List.of(full.a("moments").get(n)));
    yes(
        small.rows("moments").stream()
            .anyMatch(m -> m.o("axes").n("x") == 15 && m.s("script").contains("p16 ")));
    yes(
        !WorldMoments.generate(p.copy().with("key", "other"), false, null)
            .get("key")
            .equals(small.get("key")));
    rejects(() -> WorldMoments.generate(p, false, -1));
    rejects(() -> WorldMoments.generate(graph("snow", "drop"), false, null));
    var weather = graph("snow", "day");
    yes(!WorldMoments.generate(weather, false, null).o("groups").containsKey("snowfall"));
    weather
        .o("discovery")
        .a("calls")
        .add(obj("at", "day/day.c:1", "capsule", "snow", "function", "snow_lies_on"));
    yes(WorldMoments.generate(weather, false, null).o("groups").containsKey("snowfall"));
    weather.o("discovery").o("errors").put("snow", "broken");
    rejects(() -> WorldMoments.generate(weather, false, null));
    try (var t = new Temp()) {
      var one = WorldMoments.generate(graph("redstone_ore", "cells"), false, 0);
      WorldMoments.export(one, t.at("inputs"));
      eq(read(t.at("inputs/00000")), one.rows("moments").getFirst().get("script"));
      rejects(() -> WorldMoments.export(one, t.at("inputs")));
    }
    var border = graph("play", "cells");
    border
        .o("discovery")
        .a("calls")
        .add(obj("at", "play/play.c:1", "capsule", "cells", "function", "world_set"));
    var rows = WorldMoments.generate(border, true, null).rows("moments");
    eq(rows.size(), 48);
    eq(rows.stream().map(m -> m.s("script")).distinct().count(), 48L);
    var limits =
        Map.of(
            "x-",
            "-32 62 8,-33 62 8",
            "x+",
            "47 62 8,48 62 8",
            "y-",
            "8 0 8,8 -1 8",
            "y+",
            "8 127 8,8 128 8",
            "z-",
            "8 62 -32,8 62 -33",
            "z+",
            "8 62 47,8 62 48");
    for (var m : rows) {
      var axes = m.o("axes");
      var points = limits.get(axes.s("face")).split(",");
      String s = m.s("script"), op = axes.s("action");
      int left = s.indexOf(op + points[0]), right = s.indexOf(op + points[1]);
      yes(left >= 0 && right >= 0);
      eq(left < right, axes.s("order").equals("inside first"));
    }
  }

  static byte[] framed(String... values) throws IOException {
    var out = new ByteArrayOutputStream();
    for (var value : values) frame(out, bytes(value));
    return out.toByteArray();
  }

  static void traces() throws Exception {
    String state = " 1 ab -1 20 0 200- 200- 0 0\n",
        trace = "l" + state + "u" + state + " 8 62 8 74 0\n= 1 a\nt" + state;
    var good = framed("official", trace);
    eq(Tank.unpack(new ByteArrayInputStream(good), "official", 1), List.of(trace));
    for (var raw :
        List.of(
            Arrays.copyOf(good, good.length - 1),
            Arrays.copyOf(good, good.length + 1),
            framed("wrong", trace),
            framed("official", "")))
      rejects(() -> Tank.unpack(new ByteArrayInputStream(raw), "official", 1));
    var question =
        obj(
            "index",
            7,
            "key",
            "id",
            "group",
            "ore",
            "script",
            "lu8 62 8t1",
            "probes",
            List.of(obj("effect", "lit ore", "x", 8, "y", 62, "block", 73)));
    var batch =
        obj(
            "scope",
            "test",
            "graph",
            "graph",
            "key",
            "batch",
            "groups",
            obj("ore", obj()),
            "moments",
            List.of(question),
            "outside",
            List.of());
    var a = List.of(trace);
    var quiet = List.of(trace.replace(" 74 ", " 73 "));
    eq(Tank.compare(batch, a, a, null, null).code(), 2);
    eq(Tank.compare(batch, a, a, a, a).code(), 0);
    eq(Tank.compare(batch, quiet, quiet, quiet, quiet).code(), 2);
    eq(Tank.compare(batch, a, a, a, quiet).code(), 2);
    eq(Tank.compare(batch, a, quiet, a, a).code(), 1);
    for (String s :
        List.of(
            "",
            ".\n",
            trace + "!\n",
            trace.substring(0, trace.length() - 1),
            trace.replace("u ", "p "))) {
      yes(!Tank.complete(question.s("script"), s));
      var bad = List.of(s);
      eq(Tank.compare(batch, bad, bad, bad, bad).code(), 2);
    }
    var wrong = List.of(trace.replace("u 1 ", "u 2 "));
    var result = Tank.compare(batch, wrong, wrong, a, a);
    eq(result.code(), 1);
    var first = result.data().o("first");
    eq(first.get("action"), "u");
    eq(first.n("checkpoint"), 2);
    eq(first.get("field"), "World.rand");
    eq(first.o("moment").n("index"), 7);
    eq(Tank.divergence(trace.replace("t ", "+ sand 0 0 0 0 0 0 12\nt "), trace).n("tick"), 1);
    var p = Graph.plan(Graph.discovery(List.of("flower", "sand")), false);
    var one = WorldMoments.generate(p, false, 0);
    var sources = p.o("discovery").o("sources");
    var sim = Tank.replay(one, false, sources);
    eq(sim.code(), 2);
    eq(sim.data().n("issues"), 0);
    eq(sim.data().o("groups").o("flower+sand").o("effects"), obj("item", 1, "fall", 1));
    rejects(() -> Tank.replay(one, false, sources.copy().with("missing", "wrong")));
  }

  static void generatorCompatibility() throws Exception {
    try (var tmp = new Temp()) {
      Files.writeString(
          tmp.at("judge.c"),
          "#define PALETTE \"0:1 1:1 12:1 73:1 74:1 78:8 3:1 89:1 35:16 37:1\"\n");
      var generator = new Situations(tmp.dir);
      var dir = tmp.at("questions");
      generator.generate(2, 1, dir);
      eq(
          hash(dir.resolve("00000")),
          "8461bc91f154b7751089a9ab8815fc4eaa27f608cd70ac26dc82a907fbd3e241");
      rejects(() -> generator.generate(1, 2, dir));
      var cases = Files.write(tmp.at("cases"), framed("oracle", "a", "answer", "b", "answer"));
      var out = Files.createDirectory(tmp.at("kept"));
      Situations.unpack(cases, out);
      eq(read(out.resolve("kept000")), "a");
      eq(read(out.resolve("kept001")), "b");
      rejects(() -> Situations.unpack(cases, out));
      Files.write(cases, framed("oracle", "unpaired"));
      rejects(() -> Situations.unpack(cases, out));
    }
  }

  static void runAll(Path binary, Path slots) throws Exception {
    new MomentChecks(binary, slots).handoffs();
    generation();
    traces();
    generatorCompatibility();
    System.err.println(
        "+ fault signatures, world generation, trace attribution and simulator replay");
  }
}
