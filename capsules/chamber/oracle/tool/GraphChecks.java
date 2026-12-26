package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

final class GraphChecks extends Checks {
  GraphChecks(Path binary, Path slots) {
    super(binary, slots);
  }

  static Obj node(String name, String reads, String writes) {
    return obj(
        "name",
        name,
        "reads",
        reads.isEmpty() ? List.of() : List.of(reads),
        "writes",
        writes.isEmpty() ? List.of() : List.of(writes));
  }

  static Obj graph(Object... capsules) {
    return obj("schema", 1, "game", "b1.7.3", "variant", "vanilla", "capsules", List.of(capsules));
  }

  static Obj plan(Obj graph) throws Exception {
    return Graph.plan(graph, false);
  }

  static Obj obs(Obj report) {
    return report.rows("cases").getFirst().o("observations");
  }

  static Result execute(Obj plan, Obj observations) throws Exception {
    return GraphRunner.execute(plan, observations, false, 4);
  }

  static Obj value(int revision, Object value) {
    return obj("revision", revision, "value", value);
  }

  void interactions() throws Exception {
    var world = Graph.named("world");
    var shortPlan = plan(world);
    var full = Graph.plan(world, true);
    eq(shortPlan.o("interactions").size(), 18);
    eq(shortPlan.a("external").size(), 10);
    eq(shortPlan.a("adapters"), List.of("chest", "terrain"));
    eq(shortPlan.a("cases").size(), 4);
    eq(full.a("cases").size(), 8);
    eq(covered(shortPlan.rows("cases")), covered(full.rows("cases")));
    yes(!shortPlan.s("key").equals(full.get("key")));
    Collections.reverse(world.a("capsules"));
    eq(plan(world), shortPlan);
    var incomplete = Audit.audit(binary, shortPlan, Audit.template(shortPlan));
    for (var k : incomplete.keySet()) eq(incomplete.o(k).get("verdict"), OPEN);
    var same =
        graph(node("left", "seed", ""), node("right", "seed", "")).with("inputs", List.of("seed"));
    var separate = plan(same);
    yes(separate.o("interactions").isEmpty());
    eq(separate.a("isolated"), List.of("left", "right"));
    eq(execute(separate, null).code(), 2);
    same.remove("inputs");
    eq(plan(same).a("missing_inputs"), List.of("seed"));
    yes(plan(graph("slots", "transfer").with("variant", "example")).a("adapters").isEmpty());
    var chain =
        graph(node("a", "", "blocks"), node("b", "blocks", "light"), node("c", "light", ""));
    for (var bad :
        List.of(
            graph("slots", "slots"),
            graph("slots", "undefined"),
            graph("slots", node("transfer", "", "")),
            graph("slots", node("x; y", "", "")),
            graph("slots", node("x", "", "").with("writes", List.of("a", "a"))),
            chain.copy().with("schema", true),
            chain.copy().with("axes", obj("x", List.of())),
            chain.copy().with("contracts", obj("missing", obj())))) rejects(() -> plan(bad));
    var p = plan(chain);
    var report = Audit.template(p);
    var points = obs(report);
    var up = p.strings("external").getFirst();
    var down = p.strings("external").getLast();
    for (var k : points.keySet())
      points.o(k).with("sent", value(8, "test")).with("received", value(8, "test"));
    eq(execute(p, report).code(), 2);
    points.o(down).o("parents").put(up, 8);
    eq(execute(p, report).code(), 0);
    points.o(down).o("parents").put(up, 7);
    var stale = execute(p, report);
    eq(stale.code(), 1);
    eq(stale.data().o("external").o(up).get("verdict"), PASS);
    eq(
        stale.data().o("external").o(down).o("first").o(FAIL).o("checks"),
        obj("handoff", PASS, "input revision " + up, FAIL));
    points.o(up).o("received").put("value", "different");
    eq(Audit.audit(binary, p, report).o(up).get("verdict"), FAIL);
    var writes = plan(graph(node("a", "", "x"), node("b", "", "x")));
    var both = Audit.template(writes);
    eq(obs(both).size(), 2);
    for (var k : obs(both).keySet())
      for (int i = 0; i < 2; i++)
        obs(both).o(k).rows("writes").get(i).with("read", i).with("commit", i + 1);
    eq(execute(writes, both).code(), 0);
    obs(both).o("x:writes:a>b").rows("writes").getLast().put("read", 0);
    obs(both).remove("x:writes:b>a");
    eq(execute(writes, both).code(), 1);
    obs(both).clear();
    eq(execute(writes, both).code(), 2);
    var profile = obj("capabilities", List.of("inventory"), "material", "4:0");
    var doc =
        graph(node("a", "", "pile"), node("b", "pile", "")).with("contracts", obj("pile", profile));
    var inventory = plan(doc);
    var saved = Audit.template(inventory);
    String k = inventory.strings("external").getFirst();
    var point = obs(saved).o(k);
    point.with("sent", value(1, 5)).with("received", value(1, 5));
    eq(
        point.o("criteria").keySet(),
        Set.of("conservation", "isolation", "determinism", "concurrency"));
    point.put(
        "criteria",
        obj(
            "isolation",
            obj("neighbor_before", 0, "neighbor_after", 0),
            "determinism",
            obj("runs", List.of(5, 5)),
            "concurrency",
            obj("available", 5, "accepted", List.of(5, 0)),
            "conservation",
            obj(
                "before",
                5,
                "carried",
                5,
                "stored",
                0,
                "cursor",
                0,
                "ground",
                0,
                "material",
                "4:0")));
    eq(Audit.audit(binary, inventory, saved).o(k).get("verdict"), PASS);
    point.o("criteria").o("conservation").put("carried", 6);
    eq(Audit.audit(binary, inventory, saved).o(k).get("verdict"), FAIL);
    profile.put("material", "5:0");
    rejects(() -> Audit.audit(binary, plan(doc), saved));
    saved.a("cases").add(saved.a("cases").getFirst());
    rejects(() -> Audit.audit(binary, inventory, saved));
  }

  static void terrain() throws Exception {
    var probe = execute(plan(Graph.named("terrain")), null);
    eq(probe.code(), 0);
    var cases = probe.data().o("experiments").o("terrain").o("checks");
    eq(cases.o("partition").n("matched"), 9);
    eq(cases.o("fixtures").get("verdict"), PASS);
    yes(!cases.containsKey("official"));
    var coords = Terrain.square(0, 0, 1);
    var ref = Terrain.chunks(List.of("h 0 0 1111111111111111"), coords);
    eq(Terrain.compare(ref, Map.of()).get("verdict"), OPEN);
    eq(Terrain.compare(ref, Map.of(coords.getFirst(), "2".repeat(16))).get("verdict"), FAIL);
    for (var line : List.of("", "h 1 0 1111111111111111", "h 0 0 nonsense"))
      rejects(() -> Terrain.chunks(List.of(line), coords));
  }

  record Fixture(Path root) {
    void module(String name, String header, String... body) throws IOException {
      var d = Files.createDirectories(root.resolve(name));
      Files.writeString(d.resolve("capsule.h"), "#pragma once\n" + header + "\n");
      Files.writeString(
          d.resolve(name + ".c"), "#include \"capsule.h\"\n" + String.join("\n", body) + "\n");
    }

    Obj scan(String... names) throws Exception {
      return new Graph().build(Graph.discovery(List.of(names)), false, root);
    }
  }

  static void contracts() throws Exception {
    try (var tmp = new Temp()) {
      var f = new Fixture(tmp.dir);
      String use = "#include \"../types/capsule.h\"\n";
      f.module("types", "typedef struct { int count; } bag;");
      f.module("put", use + "void add(bag *b);", "void add(bag *b) { b->count++; }");
      f.module(
          "get", use + "int total(const bag *b);", "int total(const bag *b) { return b->count; }");
      var p = f.scan("put", "get");
      var k = "c.types.bag:handoff:put>get";
      eq(p.a("external"), List.of(k));
      eq(f.scan("get", "put"), p);
      eq(execute(p, null).code(), 2);
      var data = Audit.template(p);
      var point = obs(data).o(k);
      point.put("sent", value(1, 9));
      eq(Audit.audit(null, p, data).o(k).get("verdict"), OPEN);
      point.put("received", value(1, 9));
      eq(Audit.audit(null, p, data).o(k).get("verdict"), PASS);
      point.o("received").put("value", 8);
      eq(Audit.audit(null, p, data).o(k).get("verdict"), FAIL);
      Files.writeString(tmp.at("put/judge.c"), "invalid");
      eq(data.get("plan"), f.scan("put", "get").get("key"));
      for (var file : List.of("types/capsule.h", "put/put.c")) {
        Files.writeString(tmp.at(file), "\n", StandardOpenOption.APPEND);
        var changed = f.scan("put", "get");
        var before = data;
        rejects(() -> Audit.audit(null, changed, before));
        data = Audit.template(changed);
      }
      f.module("other", "typedef struct { float x; } bag;\nvoid set(bag *b);");
      f.module("reader", use + "int read_it(bag b);");
      f.module("raw", "void fill(unsigned char *buffer);");
      f.module("view", "int peek(const unsigned char *buffer);");
      var isolated = f.scan("get", "reader", "other", "raw", "view");
      yes(isolated.o("discovery").o("errors").isEmpty());
      yes(isolated.o("interactions").isEmpty());
      eq(isolated.a("isolated").size(), 5);
      f.module(
          "put",
          "#include \"../get/capsule.h\"\nvoid add(bag *b);",
          "void add(bag *b) { if (total(b)) b->count++; }");
      var info = Contracts.review(f.scan("put", "get").o("discovery"));
      eq(
          info.a("related_calls"),
          List.of(
              obj(
                  "resource",
                  "c.types.bag",
                  "caller",
                  "put",
                  "callee",
                  "get",
                  "function",
                  "total",
                  "at",
                  "put/put.c:2")));
      yes(info.a("shared_arguments").isEmpty());
      f.module("broken", "void bad(;");
      var partial = f.scan("put", "get", "broken", "absent");
      eq(partial.o("discovery").o("errors").keySet(), Set.of("broken", "absent"));
      eq(partial.a("external").size(), 1);
      eq(execute(partial, null).code(), 2);
      rejects(() -> f.scan("put", "../get"));
      rejects(() -> f.scan("put", "put"));
      var doc =
          Graph.discovery(List.of("put", "get"))
              .with(
                  "contracts",
                  obj("c.types.bag", obj("capabilities", List.of("inventory"), "material", "4:0")))
              .with("axes", obj("tick", List.of("before", "after")));
      var extra = new Graph().build(doc, false, tmp.dir);
      yes(extra.o("catalog").containsKey("conservation"));
      eq(extra.a("cases").size(), 2);
      yes(p.o("catalog").isEmpty());
      f.module("types", "typedef struct pack { int count; } bag;\ntypedef struct { int m; } Bag;");
      f.module("put", use + "struct pack make(void);");
      f.module("extra", use + "void take(Bag b);");
      var tag = f.scan("put", "get", "extra");
      eq(tag.a("external"), List.of("c.types.pack:handoff:put>get"));
      eq(tag.a("isolated"), List.of("extra"));
      f.module("first", "void write_a(unsigned char *buf);");
      f.module("last", "void write_b(unsigned char *buf);");
      f.module(
          "driver",
          "",
          "#include \"../first/capsule.h\"",
          "#include \"../last/capsule.h\"",
          "void test(unsigned char *a, unsigned char *b, void (*hook)(unsigned char *)) {",
          "/* write_a(a); write_b(a); */ write_a(a); write_b(b); hook(a); write_a(b); write_b(b);"
              + " }");
      var both = f.scan("driver", "first", "last");
      var facts = both.o("discovery");
      eq(facts.a("calls").size(), 4);
      eq(facts.a("indirect_calls").size(), 1);
      eq(facts.a("shared_arguments").size(), 1);
      eq(facts.rows("shared_arguments").getFirst().get("argument"), "b");
      eq(
          both.strings("external").stream()
              .map(id -> both.o("interactions").o(id).a("order"))
              .toList(),
          List.of(List.of("first", "last"), List.of("last", "first")));
    }
    var terrain = plan(Graph.discovery(List.of("terrain", "land", "climate", "ground", "caves")));
    var d = terrain.o("discovery");
    yes(d.o("errors").isEmpty());
    eq(terrain.a("adapters"), List.of("terrain"));
    eq(
        d.rows("shared_arguments").stream().map(x -> x.s("argument")).toList(),
        List.of("w", "blocks"));
    eq(d.rows("shared_arguments").getFirst().get("resource"), "c.climate.weather");
    yes(terrain.a("external").contains("c.climate.weather:handoff:climate>ground"));
    eq(terrain.a("external").size(), 3);
    eq(terrain.o("interactions").o("weather:handoff:climate>ground").get("adapter"), "terrain");
  }

  static void runAll(Path binary, Path slots) throws Exception {
    new GraphChecks(binary, slots).interactions();
    terrain();
    contracts();
    System.err.println(
        "+ resource plans, attribution, terrain partitions and C contract discovery");
  }
}
