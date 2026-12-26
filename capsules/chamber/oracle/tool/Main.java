package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

/** Worldline CLI. Preserve the distinction between a refutation (1) and missing evidence (2). */
public final class Main extends Tool {
  static final List<String> NATIVE =
      List.of(
          "watch",
          "fast",
          "build",
          "shape",
          "mutate",
          "calibrate",
          "time",
          "moment",
          "holdout",
          "queue",
          "record",
          "lab",
          "raw-echo");
  static final List<String> PROGRAMS = List.of("diff", "verify", "ask");

  static int report(Result r) {
    System.out.println(pretty(r.data()));
    return r.code();
  }

  static Result doctor(boolean live) throws Exception {
    var required = obj();
    var environment = obj();
    for (var name : List.of("bash", "clang", "gcc", "git", "flock", "sha256sum")) {
      var path = run(5, "bash", "-c", "command -v " + name);
      required.put(name, path.code() == 0 ? path.out().strip() : null);
    }
    for (var name : List.of("java", "javac", "capc")) {
      Path p = name.equals("capc") ? CAPC : Path.of(System.getProperty("java.home"), "bin", name);
      required.put(name, Files.isExecutable(p) ? p.toString() : null);
    }
    required.put(
        "ram",
        Files.isWritable(Path.of("/dev/shm")) && Files.isExecutable(Path.of("/dev/shm"))
            ? "/dev/shm"
            : null);
    for (var name : List.of("GAME_JDK", "WORLDLINE2", "WORLDLINE2_EVIDENCE", "JAVA_HOME"))
      environment.put(name, System.getenv(name));
    var result =
        obj(
            "required",
            required,
            "environment",
            environment,
            "tools",
            Runtime.version().toString());
    if (live) {
      var who = new Twins().identity;
      result.put("oracle", who);
      if (!who.equals(load(Replay.PIN).o("identity")))
        return new Result(result.with("live", "identity changed"), 2);
    }
    return new Result(result, required.containsValue(null) ? 2 : 0);
  }

  static int skills(List<String> names) throws IOException {
    var pages = obj();
    for (var root : List.of(CAP, ROOT))
      if (Files.isDirectory(root.resolve("skills")))
        for (var dir : children(root.resolve("skills"))) {
          var page = dir.resolve("SKILL.md");
          if (Files.isRegularFile(page)) pages.put(dir.getFileName().toString(), page.toString());
        }
    if (names.isEmpty()) return report(new Result(pages, pages.size() >= 7 ? 0 : 2));
    System.out.println(read(Path.of(pages.s(names.getFirst()))));
    return 0;
  }

  static int pilot(Path binary, Path slots, boolean live, int jobs) throws Exception {
    for (var dir : List.of(CAPS.resolve("chamber"), TRANSFER, CAPS.resolve("slots"))) {
      int code = forward(CAPC, "fast", dir);
      if (code != 0) return code;
      if (!dir.equals(TRANSFER)) {
        code = forward(CAPC, "shape", dir, "--quiet");
        if (code != 0) return code;
      }
    }
    Checks.runAll(binary, slots);
    var rows = Moments.select(false);
    int code = report(Replay.replay(binary, live ? Replay.capture(jobs, rows) : null, rows));
    if (code != 0) return code;
    code = report(Replay.evaluate(binary, Handoffs.simulate(rows), null));
    if (code != 0) return code;
    code = report(Replay.regression(binary));
    if (code != 0) return code;
    code = report(Replay.combined(binary, slots, null));
    if (code != 0) return code;
    code = report(ModPair.judge(jobs, true, live));
    if (code != 0 || !live) return code;
    code = report(Session.judge(binary, slots, true));
    return code != 0 ? code : report(new Twins().persistence());
  }

  static Result proposal(Path binary, Path out) throws Exception {
    var r = Replay.regression(binary);
    if (r.code() != 0 || !r.data().b("reduced_trigger_confirmed"))
      return new Result(r.data(), r.code() == 0 ? 2 : r.code());
    var change =
        obj(
            "status",
            "review required",
            "skill",
            "echo-chamber",
            "base",
            hash(CAP.resolve("skills/echo-chamber/SKILL.md")),
            "evidence",
            hash(Replay.PIN),
            "example",
            r.data(),
            "suggestion",
            "Cross actor contention with both sides of a spatial boundary. Check each cursor at"
                + " claim and after return.",
            "require",
            List.of("review by a person", "no lost checks", "improvement on fresh withheld tasks"));
    publish(out, change);
    return new Result(change, 0);
  }

  static int dispatch(Options a) throws Exception {
    String command = a.command;
    var args = a.args;
    boolean live = a.has("live");
    int jobs = a.jobs();
    switch (command) {
      case "doctor":
        return report(doctor(live));
      case "skills":
        return skills(args);
      case "eval", "grade":
        return report(
            Evaluation.compare(
                command.equals("grade"), Path.of(args.getFirst()), Path.of(args.getLast())));
      case "cycle":
        return Evaluation.cycle();
      case "situations":
        new Situations(Path.of(args.getFirst()))
            .generate(
                Integer.parseInt(args.get(1)),
                Long.parseLong(args.get(2)),
                Path.of(args.getLast()));
        return 0;
      case "unpack":
        Situations.unpack(Path.of(args.getFirst()), Path.of(args.getLast()));
        return 0;
      case "archive":
        return report(Archive.verify());
      case "inventory":
        return report(Archive.inventory(a.many("mods")));
      case "mods":
        if (a.has("pair")) {
          require(
              live && !a.has("calibrate"),
              "custom experiments need --live and cannot certify calibration");
          return report(ModPair.experiment(jobs, a.many("pair"), a.path("pin")));
        }
        require(!a.has("pin"), "use --pin with --pair");
        return report(ModPair.judge(jobs, a.has("calibrate"), live));
      case "catalog":
        return report(new Result(Criteria.CATALOG, 0));
      case "plan":
        {
          var rows = a.rows();
          var plan = Moments.plan(rows, a.many("mods"));
          if (a.has("script")) {
            require(!a.has("mods"), "choose a single vanilla script");
            System.out.print(Moments.script(rows.get(a.count("script", 0))));
            return 0;
          }
          var rules = Criteria.assign(Criteria.PROFILES.o("chest"));
          if (a.has("mods")) rules.add("compatibility");
          return report(new Result(plan.with("obligations", rules), 0));
        }
      case "discover":
        return report(
            Criteria.discover(
                Path.of(args.getFirst()), a.has("contracts") ? a.loadOption("contracts") : obj()));
      case "persistence":
        return report(new Twins().persistence());
      case "compose":
        {
          var result = GraphRunner.compose(a);
          if (a.has("out")) publish(a.path("out"), result.data());
          if (a.has("moments") && !a.has("plan")) result.data().remove("traces");
          return report(result);
        }
    }
    try (var tmp = new Temp()) {
      var binary = build(tmp, "chamber");
      switch (command) {
        case "coverage":
          return report(Replay.combined(binary, build(tmp, "slots"), a.loadOption("full")));
        case "session":
          return report(Session.judge(binary, build(tmp, "slots"), live));
        case "simulate":
          {
            var full = a.loadOption("full");
            var candidate = Handoffs.simulate(Moments.select(full != null));
            if (a.has("out")) publish(a.path("out"), candidate);
            return report(Replay.evaluate(binary, candidate, full));
          }
        case "assess":
          {
            String name = args.getFirst();
            var profile =
                Criteria.PROFILES.containsKey(name)
                    ? Criteria.PROFILES.o(name)
                    : load(Path.of(name));
            if (a.has("machine")) {
              var machine = profile.o(a.value("machine", ""));
              require(Boolean.FALSE.equals(machine.v("unknown_entity")), "unknown entity");
              profile = machine.o("profile");
            }
            var states = Criteria.assess(binary, profile, load(Path.of(args.getLast())));
            return report(
                new Result(
                    obj("scope", "supplied observations", "criteria", states),
                    verdict(states.values())));
          }
        case "propose":
          return report(proposal(binary, Path.of(args.getFirst())));
        case "echo":
          {
            var rows = a.rows();
            require(
                live || !a.any("out", "all") && a.count("sample", 0) == 0,
                "extra cases and evidence export require --live");
            if (a.has("plant")) return report(Replay.regression(binary));
            if (a.has("candidate"))
              return report(Replay.evaluate(binary, a.loadOption("candidate"), null));
            var data = live ? Replay.capture(jobs, rows) : null;
            var r = Replay.replay(binary, data, rows);
            if (a.has("out") && r.code() == 0) publish(a.path("out"), data);
            return report(r);
          }
        case "gate", "check":
          {
            int code = pilot(binary, build(tmp, "slots"), live, jobs);
            if (code != 0 || command.equals("check")) return code;
            return forward(CAPC, "repo", ROOT, a.has("release") ? List.of("--release") : List.of());
          }
        default:
          throw new IllegalArgumentException("unknown command");
      }
    }
  }

  static int cli(List<String> argv) throws Exception {
    String name = argv.isEmpty() ? "--help" : argv.getFirst();
    var tail = argv.isEmpty() ? List.<String>of() : argv.subList(1, argv.size());
    if (PROGRAMS.contains(name))
      try (var tmp = new Temp()) {
        boolean ask = name.equals("ask");
        if (ask && tail.size() >= 2) Files.createDirectories(Path.of(tail.getFirst()));
        return forward(build(tmp, ask ? "ask" : "wl"), ask ? Twins.OFFICIAL : name, tail);
      }
    if (name.equals("--help") || name.equals("-h")) {
      System.out.println("Worldline b1.7.3 development and evidence. See docs/toolchain.md.");
      for (var k : new TreeSet<>(Options.USAGE.keySet()))
        System.out.println("  ./wl " + k + " " + Options.USAGE.get(k));
      System.out.println("Native commands  " + String.join(" ", cmd(NATIVE, PROGRAMS)));
      return 0;
    }
    if (Options.USAGE.containsKey(name) && (tail.contains("--help") || tail.contains("-h"))) {
      System.out.println("./wl " + name + " " + Options.USAGE.get(name));
      return 0;
    }
    return dispatch(new Options(name, tail));
  }

  public static void main(String[] args) {
    try {
      System.exit(cli(List.of(args)));
    } catch (AssertionError e) {
      e.printStackTrace();
      System.exit(1);
    } catch (Exception e) {
      System.err.println("unresolved: " + e);
      if (System.getenv("WL_DEBUG") != null) e.printStackTrace();
      System.exit(2);
    }
  }
}
