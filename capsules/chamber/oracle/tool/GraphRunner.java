package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

final class GraphRunner extends Tool {
  static Result execute(Obj plan, Obj points, boolean live, int jobs) throws Exception {
    var facts = (Obj) plan.getOrDefault("discovery", obj());
    if (!facts.isEmpty() && !facts.o("errors").isEmpty())
      return new Result(
          obj("plan", plan.s("key"), "verdict", OPEN, "errors", facts.o("errors")), 2);
    var adapters = plan.strings("adapters");
    boolean full = plan.b("full");
    require(!live || !adapters.isEmpty(), "no live probe for this selection");
    var results = obj();
    Obj external;
    var tasks = plan.o("interactions");
    try (var tmp = new Temp()) {
      Path binary = null;
      for (var name : adapters) {
        try {
          Result r;
          if (name.equals("chest")) {
            binary = build(tmp, "chamber");
            r =
                Composition.compose(
                    binary, build(tmp, "slots"), Moments.select(full), "", false, live, jobs);
          } else if (name.equals("terrain")) r = Terrain.check(build(tmp, "terrain"), full, live);
          else throw new IllegalArgumentException("no runner for " + name);
          results.put(name, r.data().with("verdict", status(r.code())));
        } catch (Exception e) {
          results.put(name, obj("verdict", OPEN, "reason", e.toString()));
        }
      }
      if (points != null
          && binary == null
          && tasks.keySet().stream()
              .anyMatch(k -> tasks.o(k).a("criteria").contains("conservation")))
        binary = build(tmp, "chamber");
      external = Audit.audit(binary, plan, points);
    }
    var states = new ArrayList<>();
    for (var group : List.of(results, external))
      for (var k : group.keySet()) states.add(group.o(k).s("verdict"));
    if (!plan.a("missing_inputs").isEmpty() || !plan.a("isolated").isEmpty()) states.add(OPEN);
    int code = verdict(states);
    return new Result(
        obj(
            "plan",
            plan.s("key"),
            "verdict",
            status(code),
            "interactions",
            tasks.size(),
            "missing_inputs",
            plan.a("missing_inputs"),
            "isolated",
            plan.a("isolated"),
            "experiments",
            results,
            "external_source",
            points == null ? "none" : "supplied observations",
            "external",
            external),
        code);
  }

  static Result compose(Options a) throws Exception {
    boolean live = a.has("live"), all = a.has("all");
    if (a.has("moments")) {
      require(
          !a.any("graph", "suggest", "template", "observations", "plant", "calibrate")
              && !(live && a.has("plan")),
          "invalid Moment options");
      var plan = Graph.plan(Graph.discovery(a.many("auto")), false);
      var batch = WorldMoments.generate(plan, all, a.has("case") ? a.count("case", 0) : null);
      if (a.has("plan")) {
        if (a.has("scripts")) WorldMoments.export(batch, a.path("scripts"));
        return new Result(batch.with("mode", "questions only"), 0);
      }
      return Tank.replay(batch, live, plan.o("discovery").o("sources"));
    }
    if (!a.any("auto", "graph", "plan", "suggest", "template", "observations"))
      try (var t = new Temp()) {
        var rows = Moments.select(all || a.has("case"));
        if (a.has("case")) rows = List.of(rows.get(a.count("case", 0)));
        return Composition.compose(
            build(t, "chamber"),
            build(t, "slots"),
            rows,
            a.value("plant", ""),
            a.has("calibrate"),
            live,
            a.jobs());
      }
    require(
        !a.any("plant", "calibrate", "case"),
        "use plain compose for individual cases or fault injection");
    var graph =
        a.has("auto") || a.has("suggest") && !a.has("graph")
            ? Graph.discovery(a.many("auto"))
            : Graph.named(a.value("graph", "chest"));
    var plan = Graph.plan(graph, all);
    if (!a.any("plan", "suggest", "template"))
      return execute(plan, a.loadOption("observations"), live, a.jobs());
    require(!live && !a.has("observations"), "plan only describes the work");
    var facts = (Obj) plan.getOrDefault("discovery", obj());
    boolean incomplete = !facts.isEmpty() && !facts.o("errors").isEmpty();
    if (a.has("template")) {
      require(!incomplete, "incomplete C contracts");
      return new Result(Audit.template(plan), 0);
    }
    var experiments = obj();
    if (plan.a("adapters").contains("chest"))
      experiments.put("chest", obj("cases", Moments.select(all).size(), "checkpoints_per_case", 7));
    if (plan.a("adapters").contains("terrain")) experiments.put("terrain", Terrain.plan(all));
    var summary =
        obj(
            "interactions",
            plan.o("interactions").size(),
            "external",
            plan.a("external").size(),
            "observations",
            plan.a("external").size() * plan.a("cases").size());
    if (!facts.isEmpty())
      summary
          .with("capsules", plan.o("capsules").size())
          .with("resources", facts.o("resources").size())
          .with("shared_arguments", facts.a("shared_arguments").size())
          .with("calls", facts.a("calls").size())
          .with("incomplete", facts.o("errors").keySet().stream().sorted().toList());
    if (a.has("suggest")) {
      require(!facts.isEmpty(), "suggest needs discovery");
      return new Result(
          Contracts.review(facts)
              .with("mode", "suggestions only")
              .with("summary", summary)
              .with("plan", plan.s("key")),
          incomplete ? 2 : 0);
    }
    return new Result(
        plan.with("mode", "plan only").with("summary", summary).with("experiments", experiments),
        incomplete ? 2 : 0);
  }
}
