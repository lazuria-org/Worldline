package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

/** One closed option set per command. Reject ambiguous experiments before running any adapter. */
final class Options extends Tool {
  final String command;
  final Map<String, List<String>> flags = new LinkedHashMap<>();
  final List<String> args = new ArrayList<>();
  static final Map<String, String> USAGE =
      Map.ofEntries(
          Map.entry("doctor", "--live"),
          Map.entry("skills", "[NAME]"),
          Map.entry("archive", ""),
          Map.entry("inventory", "--mods A B"),
          Map.entry("coverage", "--full FILE"),
          Map.entry("session", "--live"),
          Map.entry("catalog", ""),
          Map.entry("persistence", ""),
          Map.entry("simulate", "--out FILE --full FILE"),
          Map.entry("propose", "FILE"),
          Map.entry("discover", "FOLDER --contracts FILE"),
          Map.entry("assess", "PROFILE OBSERVATIONS --machine ID"),
          Map.entry("mods", "--live --calibrate --jobs N --pair A B --pin FILE"),
          Map.entry("plan", "--all --sample N --seed N --mods A B --script INDEX"),
          Map.entry(
              "echo",
              "--all --sample N --seed N --jobs N --live --plant --candidate FILE --out FILE"),
          Map.entry("check", "--live --jobs N"),
          Map.entry("gate", "--live --jobs N --release"),
          Map.entry(
              "compose",
              "--auto [CAPSULE ...] --graph NAME_OR_PATH --moments --plan --suggest --template"
                  + " --scripts FOLDER --observations FILE --all --case INDEX --plant"
                  + " order|stale|loss --calibrate --live --jobs N --out FILE"),
          Map.entry("situations", "CAPSULE COUNT SEED FOLDER"),
          Map.entry("unpack", "CASES FOLDER"),
          Map.entry("cycle", ""),
          Map.entry("eval", "CONTROL.c CANDIDATE.c"),
          Map.entry("grade", "CONTROL.json CANDIDATE.json"));

  boolean has(String key) {
    return flags.containsKey(key);
  }

  boolean any(String... keys) {
    return Arrays.stream(keys).anyMatch(this::has);
  }

  List<String> many(String k) {
    return flags.getOrDefault(k, List.of());
  }

  String value(String k, String fallback) {
    return has(k) ? many(k).getFirst() : fallback;
  }

  Path path(String k) {
    return has(k) ? Path.of(value(k, "")) : null;
  }

  Obj loadOption(String k) throws IOException {
    return has(k) ? load(path(k)) : null;
  }

  int count(String k, int fallback) {
    return has(k) ? Integer.parseInt(value(k, "")) : fallback;
  }

  void one(String... keys) {
    require(
        Arrays.stream(keys).filter(this::has).count() <= 1,
        "choose one of " + String.join(", ", keys));
  }

  Options(String command, List<String> tail) {
    this.command = command;
    require(USAGE.containsKey(command), "unknown command " + command);
    var words = List.of(USAGE.get(command).split(" "));
    for (int i = 0; i < tail.size(); ) {
      String arg = tail.get(i++);
      if (!arg.startsWith("--")) {
        args.add(arg);
        continue;
      }
      var parts = arg.split("=", 2);
      var name = parts[0].substring(2);
      require(words.contains(parts[0]) && !has(name), "unknown or repeated option " + arg);
      int count =
          switch (name) {
            case "all", "live", "release", "plan", "template", "suggest", "calibrate", "moments" ->
                0;
            case "plant" -> command.equals("echo") ? 0 : 1;
            case "mods", "pair" -> 2;
            case "auto" -> -1;
            default -> 1;
          };
      var values = new ArrayList<String>();
      if (parts.length == 2) {
        require(count != 0, "unexpected value");
        values.add(parts[1]);
      }
      while (i < tail.size()
          && !tail.get(i).startsWith("--")
          && (count < 0 || values.size() < count)) values.add(tail.get(i++));
      require(count < 0 || values.size() == count, "missing value for " + arg);
      flags.put(name, values);
    }
    int n =
        switch (command) {
          case "skills" -> Math.min(args.size(), 1);
          case "propose", "discover" -> 1;
          case "eval", "grade", "assess", "unpack" -> 2;
          case "situations" -> 4;
          default -> 0;
        };
    require(args.size() == n, "usage: ./wl " + command + " " + USAGE.get(command));
    if (command.equals("compose")) {
      one("graph", "auto");
      one("plan", "suggest", "template");
      one("case", "all");
      one("plant", "calibrate");
      require(
          !has("scripts") || has("moments") && has("plan"), "--scripts requires --moments --plan");
    }
    if (command.equals("echo")) one("live", "plant", "candidate");
    require(jobs() >= 1 && jobs() <= 8, "choose 1 to 8 parallel JVMs");
  }

  int jobs() {
    return count("jobs", 4);
  }

  List<Obj> rows() {
    return Moments.select(has("all"), count("sample", 0), Long.parseLong(value("seed", "0")));
  }
}
