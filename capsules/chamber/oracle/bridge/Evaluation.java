package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

/** Local trusted submissions. The exercise, C grader and review deck belong to Capsule C. */
final class Evaluation extends Tool {
  static final Path EVALS = CAP.resolve("evals"),
      DECK = EVALS.resolve("decision-cases.json"),
      GRADER = CAP.resolve("tests/beautiful/grade.c");

  static Obj score(Path src, Temp tmp) throws Exception {
    var checks = obj();
    for (String cc : List.of("clang", "gcc")) {
      var exe = tmp.at(cc);
      boolean pass = false;
      try {
        exec(
                tmp.dir,
                null,
                20,
                cc,
                "-std=c11",
                "-O2",
                "-Wall",
                "-Wextra",
                "-Wconversion",
                "-Werror",
                "-fsanitize=undefined",
                "-fno-sanitize-recover=all",
                src.toAbsolutePath(),
                GRADER,
                "-o",
                exe)
            .ok();
        var r = exec(tmp.dir, null, 4, exe);
        pass = r.code() == 0 && r.out().strip().equals("69632");
      } catch (IOException e) {
        System.err.println(e.getMessage());
      }
      checks.put(cc, pass ? PASS : FAIL);
    }
    return obj("source", hash(src), "checks", checks);
  }

  static Set<String> passed(Obj score) {
    var checks = score.o("checks");
    var ids = new HashSet<String>();
    for (var cc : checks.keySet()) if (checks.s(cc).equals(PASS)) ids.add(cc);
    return ids;
  }

  static Set<String> review(Obj record, List<Object> deck) {
    var ids = new TreeSet<String>();
    require(record.size() == deck.size(), "one entry per task required");
    for (var item : deck) {
      var row = (Obj) item;
      String key = row.s("id");
      var flags = record.a(key);
      require(
          flags.size() == row.a("criteria").size()
              && flags.stream().allMatch(Boolean.class::isInstance),
          "expected one boolean per check");
      for (int i = 0; i < flags.size(); i++)
        if (flags.get(i).equals(true)) ids.add(key + "/" + (i + 1));
    }
    return ids;
  }

  static String outcome(Set<String> a, Set<String> b) {
    return !b.containsAll(a) ? "regression" : !a.containsAll(b) ? "improved" : "tie";
  }

  static Result compare(boolean grade, Path control, Path candidate) throws Exception {
    if (grade) {
      var deck = list(parse(read(DECK)));
      var a = review(load(control), deck);
      var b = review(load(candidate), deck);
      var lost = new TreeSet<>(a);
      lost.removeAll(b);
      var gained = new TreeSet<>(b);
      gained.removeAll(a);
      return new Result(
          obj(
              "rubric",
              hash(DECK),
              "lost",
              List.copyOf(lost),
              "gained",
              List.copyOf(gained),
              "outcome",
              outcome(a, b),
              "adoption",
              "new withheld trial and human review required"),
          lost.isEmpty() ? 0 : 1);
    }
    try (var t = new Temp()) {
      var a = score(control, t);
      var b = score(candidate, t);
      return new Result(
          obj(
              "control",
              a,
              "candidate",
              b,
              "task",
              hash(EVALS.resolve("transfer.md")),
              "grader",
              hash(GRADER),
              "skill",
              hash(CAP.resolve("skills/c-best-practices/SKILL.md")),
              "outcome",
              outcome(passed(a), passed(b)),
              "adoption",
              "review required",
              "scope",
              "one paired task, two compilers"),
          passed(b).size() == 2 ? 0 : 1);
    }
  }

  static void variants(Path dir) throws IOException {
    var source = read(TRANSFER.resolve("transfer.c"));
    int i = source.indexOf("  while (");
    require(i >= 0, "reference loop changed");
    Files.createDirectories(dir.resolve("reserved"));
    var changes =
        obj(
            "candidate", "if (request > allowance(held)) return (stacks){stock, held};",
            "reserved/unlimited",
                "if (held < 64 && request > 64 - held && stock > 64 - held) return (stacks){stock -"
                    + " 1, held + 1};",
            "reserved/overfull",
                "if (held < 64 && stock > 64 - held && request > 64 - held) return (stacks){stock -"
                    + " 1, 65};",
            "reserved/one-short",
                "if (held && held < 64 && stock >= 64 - held && request >= 64 - held) request = 63"
                    + " - held;",
            "reserved/skip-last", "if (held == 63) request = 0;",
            "reserved/no-partial", "if (request > stock) request = 0;",
            "reserved/double", "if (request < 32) request *= 2;",
            "reserved/zero", "if (!request) request = 1;",
            "reserved/only-empty", "if (held != 0) request = 0;",
            "reserved/limit", "if (stock == 64 && request == 64) request = 32;",
            "reserved/transpose", "unsigned t = request; request = stock; stock = t;",
            "reserved/round", "request &= ~1u;",
            "reserved/single", "if (stock == 1) request = 0;");
    for (String name : changes.keySet())
      Files.writeString(
          dir.resolve(name + ".c"),
          source.substring(0, i) + "  " + changes.s(name) + "\n" + source.substring(i),
          StandardOpenOption.CREATE_NEW);
  }

  static int cycle() throws Exception {
    // Supply the variants at the upstream proposal step. Keep its isolation, audit and scoring
    // unchanged.
    var script = STORE.resolveSibling("cycle.sh");
    var lines = Files.readAllLines(script);
    var steps =
        lines.stream()
            .filter(l -> l.matches("\\w+ \"\\$base/variants\\.\\w+\" \"\\$root/proposal\""))
            .toList();
    require(steps.size() == 1, "storage proposal step changed, review the adapter");
    try (var t = new Temp()) {
      variants(t.at("proposal"));
      lines.set(lines.indexOf(steps.getFirst()), "cp -R \"$1\" \"$root/proposal\"");
      return forward("bash", "-c", String.join("\n", lines), script, t.at("proposal"));
    }
  }
}
