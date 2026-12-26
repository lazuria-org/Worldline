package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

/** Build explicit resource edges first. Inferred C edges always need independent review. */
final class Graph extends Tool {
  static final Map<String, Set<String>> ADAPTERS =
      Map.of(
          "chest",
          Set.of("slots", "transfer"),
          "terrain",
          Set.of("climate", "ground", "caves", "land", "terrain"));
  static final Obj DEFAULTS = data("graphs/contracts.json");

  static Obj named(String name) throws IOException {
    return Set.of("chest", "terrain", "world").contains(name)
        ? data("graphs/" + name + ".json")
        : load(Path.of(name));
  }

  static String token(String name) {
    require(name.matches("[a-z][a-z0-9_.+-]*"), "invalid name " + name);
    return name;
  }

  static TreeSet<String> names(List<?> list) {
    var seen = new TreeSet<String>();
    for (var name : list) require(seen.add(token((String) name)), "duplicate name");
    return seen;
  }

  static Obj discovery(List<String> names) {
    return obj("schema", 1, "game", "b1.7.3", "variant", "vanilla", "discover", names);
  }

  static Obj resources(List<?> items) {
    require(items.size() >= 2, "need at least two capsules");
    var nodes = obj();
    for (var item : items) {
      String name;
      Obj ports;
      if (item instanceof String n) {
        name = n;
        ports = DEFAULTS.o(n);
      } else {
        ports = (Obj) item;
        name = token(ports.s("name"));
        require(
            ports.keySet().equals(Set.of("name", "reads", "writes")) && !DEFAULTS.containsKey(name),
            "invalid or reserved contract");
      }
      var node = obj();
      for (var op : List.of("reads", "writes")) node.put(op, new ArrayList<>(names(ports.a(op))));
      require(nodes.put(name, node) == null, "duplicate capsule");
    }
    return nodes;
  }

  static List<Obj> variants(Obj axes, boolean full) {
    require(axes.size() <= 12, "too many axes");
    int size = 1;
    var sorted = obj();
    for (var k : new TreeSet<>(axes.keySet())) {
      var v = axes.a(k);
      require(
          !v.isEmpty()
              && v.size() <= 4096 / size
              && new HashSet<>(v).size() == v.size()
              && v.stream()
                  .allMatch(
                      x ->
                          x instanceof Integer
                              || x instanceof Long
                              || x instanceof String s && !s.isEmpty()),
          "invalid axes");
      sorted.put(token(k), v);
      size *= v.size();
    }
    return Moments.plans(sorted, full);
  }

  final Obj tasks = obj(), rules = obj();
  final Set<String> used = new HashSet<>(), adapters = new TreeSet<>();
  Obj findings;

  void connect(String key, String kind, String a, String b) {
    String adapter = null;
    if (findings == null || !findings.o("resources").containsKey(key))
      for (var k : adapters) if (ADAPTERS.get(k).containsAll(List.of(a, b))) adapter = k;
    used.add(a);
    used.add(b);
    tasks.put(
        key + ":" + kind + ":" + a + ">" + b,
        obj(
            "resource",
            key,
            "kind",
            kind,
            "order",
            List.of(a, b),
            "adapter",
            adapter,
            "criteria",
            rules.getOrDefault(key, List.of())));
  }

  Obj infer(Path root, List<?> items) throws Exception {
    var selected = names(items);
    if (items.isEmpty())
      for (var d : children(root)) {
        var n = d.getFileName().toString();
        if (Files.isRegularFile(d.resolve("capsule.h")) || Files.isRegularFile(d.resolve(n + ".c")))
          selected.add(token(n));
      }
    var nodes =
        resources(
            selected.stream()
                .map(
                    n ->
                        DEFAULTS.containsKey(n)
                            ? n
                            : obj("name", n, "reads", List.of(), "writes", List.of()))
                .toList());
    findings = new Contracts().inspect(root, selected);
    var resources = findings.o("resources");
    for (var k : resources.keySet())
      for (var point : resources.rows(k)) {
        var bucket = nodes.o(point.s("capsule")).a(point.s("access"));
        if (!bucket.contains(k)) bucket.add(token(k));
      }
    return nodes;
  }

  static Obj plan(Obj data, boolean full) throws Exception {
    return new Graph().build(data, full, CAPS);
  }

  Obj build(Obj data, boolean full, Path root) throws Exception {
    require(
        Set.of("schema", "game", "variant", "capsules", "inputs", "contracts", "axes", "discover")
                .containsAll(data.keySet())
            && data.n("schema") == 1
            && data.s("game").equals("b1.7.3")
            && data.containsKey("discover") != data.containsKey("capsules"),
        "invalid graph");
    String variant = token(data.s("variant"));
    var nodes =
        data.containsKey("discover")
            ? infer(root, data.a("discover"))
            : resources(data.a("capsules"));
    var inputs = names(list(data.getOrDefault("inputs", List.of())));
    var profiles = (Obj) data.getOrDefault("contracts", obj());
    var catalog = obj();
    for (var k : profiles.keySet()) {
      var profile = profiles.o(k);
      require(
          Set.of("capabilities", "material", "created", "consumed", "delay", "budget", "invariant")
              .containsAll(profile.keySet()),
          "invalid resource contract");
      var keys = Criteria.assign(profile);
      require(!keys.isEmpty(), "empty contract");
      rules.put(token(k), keys);
      keys.forEach(key -> catalog.put(key, Criteria.CATALOG.o(key)));
    }
    var producers = new TreeMap<String, Set<String>>();
    var readers = new TreeMap<String, Set<String>>();
    for (var n : nodes.keySet())
      for (var op : List.of("reads", "writes"))
        for (var k : nodes.o(n).strings(op))
          (op.equals("reads") ? readers : producers)
              .computeIfAbsent(k, x -> new TreeSet<>())
              .add(n);
    var missing = new TreeSet<>(readers.keySet());
    missing.removeAll(producers.keySet());
    missing.removeAll(inputs);
    require(readers.keySet().containsAll(inputs), "unused external input");
    if (variant.equals("vanilla"))
      ADAPTERS.forEach(
          (k, g) -> {
            if (nodes.keySet().containsAll(g)) adapters.add(k);
          });
    for (var key : producers.keySet()) {
      var writers = producers.get(key);
      for (var a : writers)
        for (var b : readers.getOrDefault(key, Set.of()))
          if (!a.equals(b)) connect(key, "handoff", a, b);
      for (var a : writers)
        for (var b : writers)
          if (a.compareTo(b) < 0) {
            connect(key, "writes", a, b);
            connect(key, "writes", b, a);
          }
    }
    require(
        tasks.keySet().stream()
            .map(k -> tasks.o(k).s("resource"))
            .toList()
            .containsAll(profiles.keySet()),
        "contract without interaction");
    var external =
        tasks.keySet().stream()
            .filter(k -> tasks.o(k).get("adapter") == null || !tasks.o(k).a("criteria").isEmpty())
            .toList();
    var incoming = new HashMap<Object, List<String>>();
    for (var k : external) {
      var t = tasks.o(k);
      if (t.s("kind").equals("handoff"))
        incoming.computeIfAbsent(t.a("order").getLast(), x -> new ArrayList<>()).add(k);
    }
    for (var k : external) {
      var t = tasks.o(k);
      if (t.s("kind").equals("handoff"))
        t.put(
            "parents",
            incoming.getOrDefault(t.a("order").getFirst(), List.of()).stream()
                .filter(p -> !tasks.o(p).get("resource").equals(t.get("resource")))
                .toList());
    }
    var axes = (Obj) data.getOrDefault("axes", obj());
    require(axes.isEmpty() || !external.isEmpty(), "axes require external observations");
    var isolated = new TreeSet<>(nodes.keySet());
    isolated.removeAll(used);
    var plan =
        obj(
            "schema",
            1,
            "game",
            data.s("game"),
            "variant",
            variant,
            "capsules",
            nodes,
            "inputs",
            List.copyOf(inputs),
            "catalog",
            catalog,
            "contracts",
            profiles,
            "interactions",
            tasks,
            "adapters",
            List.copyOf(adapters),
            "external",
            external,
            "missing_inputs",
            List.copyOf(missing),
            "isolated",
            List.copyOf(isolated),
            "cases",
            external.isEmpty() ? List.of() : variants(axes, full),
            "full",
            full);
    if (findings != null) plan.put("discovery", findings);
    return plan.with("key", fingerprint(plan));
  }
}
