package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

class Criteria extends Tool {
  static final Obj CATALOG = data("catalog.json"), PROFILES = data("profiles.json");

  static boolean number(Object n) {
    return (n instanceof Integer || n instanceof Long) && num(n) >= 0 && num(n) <= 4294967295L;
  }

  static boolean known(Object x) {
    if (x instanceof Map<?, ?> m) return known(m.values());
    if (x instanceof Collection<?> a) return !a.isEmpty() && a.stream().allMatch(Criteria::known);
    return x != null && !"".equals(x);
  }

  static List<String> assign(Obj profile) {
    var caps = profile.strings("capabilities");
    var valid = new HashSet<String>();
    var rules = new ArrayList<String>();
    CATALOG
        .keySet()
        .forEach(
            k -> {
              var on = CATALOG.o(k).strings("on");
              valid.addAll(on);
              if (!Collections.disjoint(on, caps)) rules.add(k);
            });
    require(valid.containsAll(caps), "unknown capability");
    for (var k : List.of("material", "invariant"))
      if (profile.containsKey(k)) require(!profile.s(k).isBlank(), "empty " + k);
    for (var k : List.of("created", "consumed", "delay", "budget"))
      if (profile.containsKey(k)) require(number(profile.v(k)), "invalid " + k);
    return rules;
  }

  static List<Obj> tsv(Path file, String... required) throws IOException {
    var lines = Files.readAllLines(file);
    var names = Arrays.asList(lines.getFirst().split("\t", -1));
    require(names.containsAll(List.of(required)), "wrong headers in " + file);
    List<Obj> rows = new ArrayList<>();
    for (var line : lines.subList(1, lines.size())) {
      if (line.isBlank()) continue;
      var row = obj();
      var fields = line.split("\t", -1);
      for (int i = 0; i < Math.min(fields.length, names.size()); i++)
        row.put(names.get(i), fields[i]);
      rows.add(row);
    }
    return rows;
  }

  static Result discover(Path dir, Obj contracts) throws IOException {
    var flags = obj();
    var machines = obj();
    for (var row : tsv(dir.resolve("block-entities.tsv"), "class", "inventory")) {
      String k = row.s("class"), v = row.s("inventory");
      require(
          !k.isEmpty()
              && List.of("true", "false").contains(v)
              && v.equals(flags.getOrDefault(k, v)),
          "ambiguous block entity");
      flags.put(k, v);
    }
    boolean complete = true;
    for (var row :
        tsv(dir.resolve("blocks.tsv"), "id", "meta", "mod", "key", "block_entity_class")) {
      for (String k : List.of("mod", "key", "id", "meta"))
        require(!row.s(k).isEmpty(), "incomplete block");
      var kind = row.s("block_entity_class");
      if (kind.equals("-") || kind.isEmpty()) continue;
      String key = row.s("mod") + ":" + row.s("id") + ":" + row.s("meta");
      require(!machines.containsKey(key), "duplicate block");
      var seen = new ArrayList<>(List.of("placed"));
      if (!row.s("mod").equals("game")) seen.add("mod");
      if ("true".equals(flags.get(kind))) seen.add("inventory");
      var declared = (Obj) contracts.getOrDefault(key, obj());
      var all = new TreeSet<>(seen);
      if (declared.containsKey("capabilities")) all.addAll(declared.strings("capabilities"));
      var profile = declared.copy().with("capabilities", List.copyOf(all));
      complete &= flags.containsKey(kind);
      machines.put(
          key,
          obj(
              "name",
              row.s("key"),
              "observed",
              seen,
              "declared",
              declared,
              "profile",
              profile,
              "criteria",
              assign(profile),
              "unknown_entity",
              !flags.containsKey(kind)));
    }
    require(machines.keySet().containsAll(contracts.keySet()), "contract without machine");
    return new Result(machines, complete && !machines.isEmpty() ? 0 : 2);
  }

  static String balance(Path binary, Object... counts) throws Exception {
    if (counts.length != 7 || !Arrays.stream(counts).allMatch(Criteria::number)) return OPEN;
    return status(run(5, binary, Arrays.asList(counts)).code());
  }

  static String check(Path binary, String key, Obj profile, Object observation) throws Exception {
    if (!(observation instanceof Obj row)) return OPEN;
    var args = CATALOG.o(key).strings("observe").stream().map(row::get).toList();
    if (!known(args)) return OPEN;
    boolean ok;
    switch (key) {
      case "conservation" -> {
        if (!profile.containsKey("material") || !profile.s("material").equals(row.get("material")))
          return OPEN;
        var counts = new ArrayList<>(args);
        counts.add(1, profile.getOrDefault("created", 0));
        counts.add(2, profile.getOrDefault("consumed", 0));
        return balance(binary, counts.toArray());
      }
      case "temporality" -> {
        if (!profile.containsKey("delay") || !args.stream().allMatch(Criteria::number)) return OPEN;
        ok =
            num(args.get(1)) - num(args.get(0)) == num(profile.get("delay"))
                && num(args.get(2)) == 1;
      }
      case "stability", "concurrency" -> {
        boolean limit = key.equals("stability");
        if (!(args.getFirst() instanceof List<?> ns)
            || ns.size() < (limit ? 3 : 2)
            || !ns.stream().allMatch(Criteria::number)) return OPEN;
        Object bound = limit ? profile.get("budget") : args.get(1);
        if (!number(bound)) return OPEN;
        var values = ns.stream().mapToLong(Json::num);
        ok = (limit ? values.max().orElseThrow() : values.sum()) <= num(bound);
      }
      default -> {
        if (key.equals("determinism")) {
          if (!(args.getFirst() instanceof List<?> v) || v.size() < 2) return OPEN;
          args = list(v);
        }
        if (key.equals("persistence")) {
          if (!List.of("reload", "chunk-reload", "restart").contains(args.getLast())) return OPEN;
          args = args.subList(0, args.size() - 1);
        }
        if (key.equals("compatibility")
            && (!profile.containsKey("invariant")
                || !profile.s("invariant").equals(row.get("invariant")))) return OPEN;
        ok = args.stream().map(Json::canonical).distinct().count() == 1;
      }
    }
    return ok ? PASS : FAIL;
  }

  static Obj assess(Path binary, Obj profile, Obj observations) throws Exception {
    var rules = assign(profile);
    var result = obj();
    require(rules.containsAll(observations.keySet()), "unexpected observations");
    for (var key : rules) result.put(key, check(binary, key, profile, observations.get(key)));
    return result;
  }
}
