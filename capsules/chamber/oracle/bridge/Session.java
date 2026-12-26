package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

final class Session extends Tool {
  static final String CLIENT = "af1fa04b8006d3ef78c7e24f8de4aa56f439a74d7f314827529062d5bab6db4c";
  static final List<String> LEGS = List.of("deposit", "interrupt", "withdraw", "verify");

  static List<String> stacks(String value, int size) {
    var slots = Arrays.asList(value.split(",", -1));
    require(size < 0 || slots.size() == size, "wrong number of slots");
    for (var item : slots)
      if (!item.equals("-")) {
        require(item.matches("[0-9]+:[0-9]+:[0-9]+"), "malformed stack");
        var part = Arrays.stream(item.split(":")).mapToInt(Integer::parseInt).toArray();
        require(
            part[0] > 0 && part[0] <= 65535 && part[1] > 0 && part[1] <= 64 && part[2] <= 65535,
            "invalid stack");
      }
    return slots;
  }

  static int amount(List<String> items) {
    return items.stream()
        .filter(s -> s.startsWith("4:") && s.endsWith(":0"))
        .mapToInt(s -> Integer.parseInt(s.split(":")[1]))
        .sum();
  }

  static List<String> step(Path program, List<String> state, int index, String button)
      throws Exception {
    require(state.size() == 68, "expected 68 slots");
    String s = run(5, program, button, index, state).ok().out();
    require(s.chars().filter(c -> c == '\n').count() == 1, "incomplete inventory projection");
    return stacks(s.strip(), 68);
  }

  static Obj receipt(Obj a, Obj b) {
    require(a.equals(b), "wire repeats disagree");
    return obj(
        "session",
        a,
        "runs",
        List.of(digest(bytes(spaced(a, true))), digest(bytes(spaced(b, true)))));
  }

  static Obj verify(Obj d) {
    Obj s = d.o("session"), i = s.o("identity");
    require(receipt(s, s).equals(d), "corrupted repeat");
    require(
        CLIENT.equals(i.get("client"))
            && Twins.JAR.equals(i.get("server"))
            && i.n("protocol") == 1
            && i.s("official").equals(data("chest.evidence.json").o("identity").s("official"))
            && i.s("tools").startsWith("openjdk version \"21.")
            && i.s("wire").matches("[a-f0-9]{64}")
            && s.o("legs").keySet().equals(Set.copyOf(LEGS)),
        "wrong wire scope");
    return s.o("legs");
  }

  final Map<String, List<String>> statuses = new LinkedHashMap<>();
  final Path binary, slots;
  List<String> saved;
  int ticks, observations;

  Session(Path binary, Path slots) {
    this.binary = binary;
    this.slots = slots;
    for (var key :
        List.of(
            "conservation",
            "synchronization",
            "persistence",
            "isolation",
            "recovery",
            "stability",
            "slots")) statuses.put(key, new ArrayList<>());
  }

  void check(String k, Object... row) throws Exception {
    statuses.get(k).add(Criteria.check(binary, k, obj("material", "4:0", "budget", 0), obj(row)));
  }

  void same(Object a, Object b) {
    statuses.get("slots").add(a.equals(b) ? PASS : FAIL);
  }

  record Point(List<String> tile, List<String> actor, int drops) {}

  void leg(String phase, Obj leg) throws Exception {
    var server = leg.strings("server");
    var client = leg.strings("client");
    var header = server.getFirst().split(" ");
    require(header.length == 3 && header[0].equals("start"), "missing world load");
    var start = stacks(header[1], 27);
    var sentinel = cmd(Collections.nCopies(26, "-"), "1:3:0");
    check("isolation", "neighbor_before", sentinel, "neighbor_after", stacks(header[2], 27));
    if (phase.equals("interrupt")) {
      require(server.size() == 1 && client.isEmpty(), "interruption after login");
      check("recovery", "committed", saved.subList(0, 27), "recovered", start);
      return;
    }
    if (saved != null)
      check(
          "persistence", "saved", saved.subList(0, 27), "restored", start, "operation", "restart");
    var timeline = new HashMap<Integer, Point>();
    int last = -1;
    for (var line : server.subList(1, server.size())) {
      var f = line.split(" ");
      int at = Integer.parseInt(f[0]);
      require(f.length == 5 && at >= 0 && (last == -1 || at == last + 1), "gap in timeline");
      last = at;
      var tile = stacks(f[1], 27);
      var actor = stacks(f[2], 41);
      var drops = stacks(f[4], -1);
      require(drops.getFirst().equals("-"), "malformed ground");
      timeline.put(at, new Point(tile, actor, drops.size() - 1));
      ticks++;
      check(
          "conservation",
          "material",
          "4:0",
          "before",
          8,
          "stored",
          amount(tile),
          "carried",
          amount(actor.subList(0, 40)),
          "cursor",
          amount(actor.subList(40, 41)),
          "ground",
          amount(drops));
      check("isolation", "neighbor_before", sentinel, "neighbor_after", stacks(f[3], 27));
    }
    var idle = new ArrayList<Integer>();
    var expected = saved;
    boolean deposit = phase.equals("deposit");
    var labels =
        cmd(
            "open",
            phase.equals("verify") ? List.of() : List.of("cursor", "settled"),
            "idle1",
            "idle2",
            "idle3");
    require(client.size() == labels.size(), "missing client points");
    last = -1;
    for (var line : client) {
      var f = line.split(" ");
      var label = f[0];
      int tick = Integer.parseInt(f[1]);
      require(
          f.length == 4
              && label.equals(labels.removeFirst())
              && tick > last
              && timeline.containsKey(tick),
          "out of order client point");
      last = tick;
      var point = timeline.get(tick);
      var actual = cmd(point.tile, point.actor);
      var actor = stacks(f[3], 41);
      check("synchronization", "server", actual, "client", cmd(stacks(f[2], 27), actor));
      observations++;
      switch (label) {
        case "open" -> {
          same(start, point.tile);
          if (deposit) {
            same(Collections.nCopies(27, "-"), point.tile);
            same("4:8:0", actor.get(1));
            expected = actual;
          } else {
            check("persistence", "saved", saved, "restored", actual, "operation", "restart");
            if (phase.equals("withdraw"))
              check("recovery", "committed", saved, "recovered", actual);
          }
        }
        case "cursor", "settled" ->
            expected = step(slots, expected, deposit == label.equals("cursor") ? 28 : 0, "left");
        default -> idle.add(point.drops);
      }
      same(expected, actual);
    }
    check("stability", "samples", idle);
    saved = expected;
  }

  Result grade(Obj d) throws Exception {
    var legs = verify(d);
    for (var phase : LEGS) leg(phase, legs.o(phase));
    var results = obj();
    statuses.forEach((k, v) -> results.put(k, status(verdict(v))));
    return new Result(
        obj(
            "scope",
            "official client and server, inventory and visible chest, 4:0, restart and interrupted"
                + " restore",
            "ticks",
            ticks,
            "checkpoints",
            observations,
            "positions",
            68,
            "criteria",
            results,
            "stability",
            "loaded dropped item entities at three idle points per leg, budget zero",
            "receipt",
            d.a("runs").getFirst()),
        verdict(results.values()));
  }

  static Result judge(Path binary, Path slots, boolean live) throws Exception {
    var pinned = data("inventory.evidence.json");
    verify(pinned);
    var observed = live ? receipt(Wire.capture(), Wire.capture()) : pinned;
    var r = new Session(binary, slots).grade(observed);
    r.data().put("mode", live ? "live" : "pinned");
    require(
        observed.o("session").o("identity").equals(pinned.o("session").o("identity")),
        "wire identity changed");
    return observed.equals(pinned)
        ? r
        : new Result(r.data().with("disagreement", "wire evidence changed"), 1);
  }
}
