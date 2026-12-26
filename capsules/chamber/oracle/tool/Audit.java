package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

final class Audit extends Tool {
  static Obj blank(Obj task) {
    var point = obj();
    if (task.s("kind").equals("handoff")) {
      for (var k : List.of("sent", "received")) point.put(k, obj("revision", null, "value", null));
      var parents = obj();
      task.strings("parents").forEach(k -> parents.put(k, null));
      point.put("parents", parents);
    } else
      point.put(
          "writes",
          task.strings("order").stream()
              .map(k -> obj("by", k, "read", null, "commit", null))
              .toList());
    var criteria = obj();
    for (var k : task.strings("criteria")) {
      var row = obj();
      Criteria.CATALOG.o(k).strings("observe").forEach(m -> row.put(m, null));
      if (k.equals("conservation")) row.put("material", null);
      if (k.equals("compatibility")) row.put("invariant", null);
      criteria.put(k, row);
    }
    return point.with("criteria", criteria);
  }

  static Obj template(Obj plan) {
    require(!plan.a("external").isEmpty(), "no external observations");
    var cases = new ArrayList<>();
    for (var axes : plan.rows("cases")) {
      var points = obj();
      for (var k : plan.strings("external")) points.put(k, blank(plan.o("interactions").o(k)));
      cases.add(obj("axes", axes, "observations", points));
    }
    return obj("plan", plan.s("key"), "cases", cases);
  }

  static boolean revision(Object v) {
    return (v instanceof Integer || v instanceof Long) && num(v) >= 0;
  }

  static String handoff(Obj p) {
    for (var k : List.of("sent", "received"))
      if (!(p.get(k) instanceof Obj v)
          || !revision(v.get("revision"))
          || !Criteria.known(v.get("value"))) return OPEN;
    return fingerprint(p.o("sent")).equals(fingerprint(p.o("received"))) ? PASS : FAIL;
  }

  static String serial(Obj task, Obj p) {
    if (!(p.get("writes") instanceof List<?> writes) || writes.size() != 2) return OPEN;
    for (int i = 0; i < 2; i++)
      if (!(writes.get(i) instanceof Obj w)
          || !revision(w.get("read"))
          || !revision(w.get("commit"))
          || !task.a("order").get(i).equals(w.get("by"))) return OPEN;
    var rows = p.rows("writes");
    return rows.stream().allMatch(w -> num(w.get("commit")) > num(w.get("read")))
            && rows.getFirst().get("commit").equals(rows.getLast().get("read"))
        ? PASS
        : FAIL;
  }

  static Obj observe(Path binary, Obj task, Obj profile, Object point, Obj points)
      throws Exception {
    if (!(point instanceof Obj p)) return obj("observation", OPEN);
    var states = obj();
    if (task.s("kind").equals("handoff")) {
      states.put("handoff", handoff(p));
      var parents = (Obj) p.getOrDefault("parents", obj());
      require(task.a("parents").containsAll(parents.keySet()), "unexpected input revision");
      for (var k : task.strings("parents")) {
        Object used = parents.get(k),
            expected =
                points.get(k) instanceof Obj src && src.get("received") instanceof Obj r
                    ? r.get("revision")
                    : null;
        states.put(
            "input revision " + k,
            !revision(used) || !revision(expected) ? OPEN : used.equals(expected) ? PASS : FAIL);
      }
    } else states.put("write order", serial(task, p));
    var criteria = (Obj) p.getOrDefault("criteria", obj());
    if (profile != null) states.putAll(Criteria.assess(binary, profile, criteria));
    else require(criteria.isEmpty(), "unexpected criteria");
    return states;
  }

  static Obj audit(Path binary, Obj plan, Obj supplied) throws Exception {
    var samples = new LinkedHashMap<String, Obj>();
    var external = plan.strings("external");
    for (var axes : plan.rows("cases")) samples.put(fingerprint(axes), null);
    if (supplied != null) {
      require(supplied.s("plan").equals(plan.s("key")), "wrong plan");
      for (var row : supplied.rows("cases")) {
        var id = fingerprint(row.o("axes"));
        var points = row.o("observations");
        require(
            samples.containsKey(id)
                && external.containsAll(points.keySet())
                && samples.put(id, points) == null,
            "unknown or duplicate observation");
      }
    }
    var results = obj();
    for (var name : external) {
      var t = plan.o("interactions").o(name);
      var profile = (Obj) plan.o("contracts").get(t.get("resource"));
      var counts = obj(PASS, 0, FAIL, 0, OPEN, 0);
      var first = obj();
      var states = new HashSet<>();
      for (var axes : plan.rows("cases")) {
        var points = Objects.requireNonNullElse(samples.get(fingerprint(axes)), obj());
        var checks = observe(binary, t, profile, points.get(name), points);
        var state = status(verdict(checks.values()));
        states.add(state);
        counts.put(state, counts.n(state) + 1);
        if (!state.equals(PASS)) first.putIfAbsent(state, obj("axes", axes, "checks", checks));
      }
      results.put(name, obj("counts", counts, "first", first, "verdict", status(verdict(states))));
    }
    return results;
  }
}
