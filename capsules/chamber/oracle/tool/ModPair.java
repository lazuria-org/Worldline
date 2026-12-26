package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.concurrent.Callable;

/**
 * Repeat loader-only, each mod alone, then both together. A conflict is a failure outside
 * calibration.
 */
final class ModPair extends Tool {
  static final List<String> NAMES =
      List.of("worldline-probe-pd-mlmp-recipe-a-server", "worldline-probe-pd-mlmp-recipe-b-server");
  static final List<String> ARMS = List.of("loader", "a", "b", "ab");
  static final Path SCRIPT = HERE.resolve("recipe.script");

  record Mod(String name, String hash, Path archive) {
    List<String> spec() {
      return List.of(name, hash);
    }
  }

  final Twins twins;
  final Mod loader;
  final List<Mod> mods = new ArrayList<>();
  final List<String> rules = new ArrayList<>();
  final String manifest, script;

  Mod resolve(String entry) throws IOException {
    var p = entry.split("@");
    require(p.length == 2 && p[1].matches("[0-9a-f]{64}"), "invalid mod digest");
    var matches =
        children(twins.root.resolve("local/mods/" + p[1])).stream()
            .filter(f -> f.toString().matches(".*\\.(jar|zip)"))
            .toList();
    require(
        matches.size() == 1 && hash(matches.getFirst()).equals(p[1]),
        "missing or changed archive " + p[0]);
    return new Mod(p[0], p[1], matches.getFirst());
  }

  ModPair(List<String> names, Path pinfile) throws Exception {
    require(
        names.size() == 2
            && !names.getFirst().equals(names.getLast())
            && names.stream().allMatch(n -> n.matches("[a-zA-Z0-9_.+-]+")),
        "choose two distinct pinned mods");
    twins = new Twins();
    script = read(SCRIPT);
    manifest =
        read(
            pinfile != null
                ? pinfile
                : twins.root.resolve(
                    "evidence/b1.7.3/modloadermp+packdoctor/server-simulation/PIN"));
    var pin = Archive.properties(manifest);
    require(
        pin.s("game").equals("b1.7.3")
            && pin.s("domain").equals("server-simulation")
            && pin.s("official.server.sha256").equals(Twins.JAR)
            && pin.s("loader.hooks").equals("modloadermp")
            && pin.s("loader.launch").equals("jar-mod")
            && !pin.containsKey("loader.2")
            && pin.getOrDefault("mod.config.dir", "-").equals("-")
            && pin.s("mod.config.sha256").equals(digest(bytes(""))),
        "unsupported server PIN");
    loader = resolve(pin.s("loader.1"));
    for (var name : names) {
      var entries =
          pin.keySet().stream()
              .filter(k -> k.matches("mod\\.\\d+"))
              .map(pin::s)
              .filter(s -> s.startsWith(name + "@"))
              .toList();
      require(entries.size() == 1, "missing or ambiguous mod " + name);
      mods.add(resolve(entries.getFirst()));
    }
    for (var k : pin.keySet()) if (k.startsWith("hazard.")) rules.add("allow " + pin.s(k));
  }

  static <T> List<T> selected(List<T> options, int mask) {
    var out = new ArrayList<T>();
    for (int i = 0; i < 2; i++) if ((mask & (1 << i)) != 0) out.add(options.get(i));
    return out;
  }

  Obj trial(int mask) throws Exception {
    var chosen = selected(mods, mask);
    chosen.sort(Comparator.comparing(Mod::name));
    var driver = twins.driver;
    try (var t = new Temp()) {
      Files.createDirectory(t.at("mods"));
      Files.createDirectory(t.at("config"));
      var policy =
          cmd(
              "lockstep-policy 1",
              "own " + driver + "/official",
              "game " + Twins.jar(),
              "hooks modloadermp");
      var headers = new ArrayList<String>();
      var all = new ArrayList<>(chosen);
      all.addFirst(loader);
      for (var mod : all) {
        String header = (mod == loader ? "loader " : "mod ") + String.join(" ", mod.spec());
        headers.add(header);
        var target = t.at((mod == loader ? "" : "mods/") + mod.archive.getFileName());
        Files.copy(mod.archive, target);
        require(hash(target).equals(mod.hash), "archive changed");
        policy.add(header + " " + target);
      }
      policy.addAll(rules);
      Files.write(t.at("lockstep.policy"), policy);
      String body = script.replace("ARCHIVES", String.join("\n", headers));
      Files.writeString(t.at("input"), body);
      exec(
              t.dir,
              null,
              180,
              twins.java,
              "-Xmx1g",
              "-XX:+UseSerialGC",
              "-XX:ActiveProcessorCount=1",
              "-XX:CICompilerCount=2",
              "-Djava.awt.headless=true",
              "-javaagent:" + driver + "/lockstep-agent-r8.jar=" + t.at("lockstep.policy"),
              "-cp",
              driver.resolve("launcher"),
              "LockstepLauncher",
              driver
                  + "/official:"
                  + t.at(loader.archive.getFileName().toString())
                  + ":"
                  + Twins.jar(),
              "OfficialLockstepMain",
              t.at("input"),
              t.at("trace"),
              t.dir)
          .ok();
      return observe(Files.readAllBytes(t.at("trace")), body, headers, chosen);
    }
  }

  static Obj observe(byte[] raw, String body, List<String> headers, List<Mod> mods) {
    var lines = text(raw).lines().toList();
    String key = digest(bytes(body));
    require(
        lines.subList(0, 2).equals(List.of("lockstep-trace 3", "script " + key))
            && lines.getLast().equals("end " + lines.size())
            && lines.stream()
                .filter(s -> s.startsWith("mod ") || s.startsWith("loader "))
                .toList()
                .equals(headers),
        "wrong recipe input");
    int tick = 0;
    String player = null;
    for (var line : lines) {
      if (line.startsWith("t "))
        require(Integer.parseInt(line.split(" ")[1]) == ++tick, "missing tick");
      if (tick == 45 && line.startsWith("p 0 probe play ")) {
        require(player == null, "duplicate observer");
        player = line;
      }
    }
    require(
        tick == 45 && player != null && lines.contains("i click 0 w1 0 0 1 1"),
        "incomplete recipe");
    var registry = obj();
    for (var m : mods) {
      var ids =
          lines.stream()
              .filter(s -> s.startsWith("r item "))
              .map(s -> s.split(" "))
              .filter(f -> f[3].startsWith(m.name + ":"))
              .map(f -> Integer.parseInt(f[2]))
              .sorted()
              .toList();
      require(!ids.isEmpty(), "missing registered items");
      registry.put(m.name, ids.size() == 1 ? ids.getFirst() : ids);
    }
    var fields = obj();
    for (var pair : player.split(" "))
      if (pair.contains("=")) {
        var p = pair.split("=", 2);
        fields.put(p[0], p[1]);
      }
    require(fields.s("cursor").equals("-"), "unsettled workbench");
    return obj(
        "script",
        key,
        "trace",
        digest(raw),
        "registry",
        registry,
        "hot",
        Session.stacks(fields.s("hot"), 9));
  }

  static Obj results(Obj arms) {
    var result = obj();
    for (var arm : ARMS)
      result.put(
          arm,
          arms.rows(arm).getFirst().strings("hot").stream()
              .filter(x -> !x.equals("-"))
              .findFirst()
              .orElse("-"));
    return result;
  }

  static String conflict(Obj arms, List<String> names) {
    if (!arms.keySet().equals(Set.copyOf(ARMS))) return OPEN;
    for (int i = 0; i < 4; i++) {
      var pair = arms.rows(ARMS.get(i));
      if (pair.size() != 2
          || !pair.getFirst().equals(pair.getLast())
          || !pair.getFirst().o("registry").keySet().equals(Set.copyOf(selected(names, i)))
          || pair.getFirst().strings("hot").stream().filter(s -> !s.equals("-")).count() > 1)
        return OPEN;
    }
    var r = results(arms);
    if (!r.s("loader").equals("-")) return OPEN;
    for (int i = 0; i < 2; i++) {
      String arm = ARMS.get(i + 1), name = names.get(i);
      var id = arms.rows(arm).getFirst().o("registry").v(name);
      var ids = id instanceof List<?> l ? l : List.of(id);
      if (ids.stream().noneMatch(x -> r.s(arm).equals(x + ":1:0"))
          || !arms.rows("ab").getFirst().o("registry").v(name).equals(id)) return OPEN;
    }
    return !r.s("a").equals(r.s("b")) && List.of(r.s("a"), r.s("b")).contains(r.s("ab"))
        ? FAIL
        : OPEN;
  }

  static Result experiment(int jobs, List<String> names, Path pin) throws Exception {
    var pack = new ModPair(names, pin);
    var tasks = new ArrayList<Callable<Obj>>();
    for (int i = 0; i < 8; i++) {
      int arm = i / 2;
      tasks.add(() -> pack.trial(arm));
    }
    var runs = Twins.parallel(jobs, tasks);
    var arms = obj();
    for (int i = 0; i < 4; i++) arms.put(ARMS.get(i), runs.subList(2 * i, 2 * i + 2));
    require(pack.twins.identity.equals(pack.twins.identify()), "server driver changed");
    String status = conflict(arms, names);
    return new Result(
        obj(
            "scope",
            "b1.7.3 official server, ModLoaderMP shared recipe",
            "oracle",
            pack.twins.identity,
            "script",
            digest(bytes(pack.script)),
            "manifest",
            digest(bytes(pack.manifest)),
            "loader",
            pack.loader.spec(),
            "mods",
            pack.mods.stream().map(Mod::spec).toList(),
            "arms",
            arms,
            "compatibility",
            status,
            "conflict",
            status.equals(FAIL) ? "one recipe shadows the other" : null),
        status.equals(OPEN) ? 2 : 1);
  }

  static Result judge(int jobs, boolean calibrate, boolean live) throws Exception {
    var ref = data("recipe.evidence.json");
    var arms = ref.o("arms");
    require(
        ref.o("oracle").equals(load(Replay.PIN).o("identity"))
            && ref.s("script").equals(hash(SCRIPT))
            && ref.a("mods").stream().map(x -> list(x).getFirst()).toList().equals(NAMES)
            && conflict(arms, NAMES).equals(FAIL),
        "invalid recipe evidence");
    for (int i = 0; i < 4; i++) {
      var headers = cmd("loader " + String.join(" ", ref.strings("loader")));
      for (var mod : selected(ref.a("mods"), i))
        headers.add("mod " + String.join(" ", cmd(list(mod))));
      var shot = arms.rows(ARMS.get(i)).getFirst();
      require(
          shot.s("script")
                  .equals(
                      digest(bytes(read(SCRIPT).replace("ARCHIVES", String.join("\n", headers)))))
              && shot.a("hot").size() == 9
              && shot.s("trace").matches("[a-f0-9]{64}"),
          "invalid recipe trace");
    }
    if (live) {
      var fresh = experiment(jobs, NAMES, null).data();
      for (var k : List.of("oracle", "script", "manifest", "mods", "loader"))
        require(ref.v(k).equals(fresh.v(k)), "recipe manifest changed");
      if (!arms.equals(fresh.o("arms")))
        return new Result(
            obj(
                "compatibility",
                fresh.s("compatibility"),
                "changed",
                "recipe observations",
                "observations",
                fresh.o("arms")),
            1);
    }
    var result =
        obj(
            "mode",
            live ? "live" : "pinned",
            "scope",
            ref.s("scope"),
            "results",
            results(arms),
            "compatibility",
            FAIL,
            "reason",
            "both inputs register, only one recipe result survives");
    if (calibrate) result.put("calibration", PASS);
    return new Result(result, calibrate ? 0 : 1);
  }
}
