package wl;

import static wl.Moments.*;

import java.io.*;
import java.nio.file.*;
import java.util.*;

/** The worker receives only inputs and a scheduling fault. It never loads reference answers. */
final class Handoffs extends Tool {
  static Path compile(Temp t) throws Exception {
    var out = t.at("storage");
    String driver =
        """
        #include <stdio.h>
        #include "capsule.h"
        int main(void) {
            for (unsigned i = 0; i <= 64; i++)
                for (unsigned j = 0; j <= 64; j++) {
                    stacks r = transfer(i, j, 64);
                    printf("%u %u\\n", r.stock, r.held);
                }
            return ferror(stdout);
        }
        """;
    exec(
            t.dir,
            bytes(driver),
            20,
            "clang",
            "-std=c11",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-O2",
            "-I",
            TRANSFER,
            "-x",
            "c",
            "-",
            TRANSFER.resolve("transfer.c"),
            STORE.resolve("allowance/allowance.c"),
            "-o",
            out)
        .ok();
    return out;
  }

  static String worker(Path storage, Path slots, Obj inputs) throws Exception {
    return exec(
            storage.getParent(),
            bytes(json(inputs)),
            30,
            Path.of(System.getProperty("java.home"), "bin/java"),
            "-Dwl.root=" + ROOT,
            "-cp",
            System.getProperty("java.class.path"),
            "wl.Handoffs",
            storage,
            slots == null ? "-" : slots)
        .ok()
        .out();
  }

  static Obj simulate(List<Obj> rows) throws Exception {
    try (var t = new Temp()) {
      return (Obj) parse(worker(compile(t), null, obj("rows", rows)));
    }
  }

  record Move(int stock, int held) {}

  final Move[] moves = new Move[65 * 65];

  Handoffs(Path storage) throws Exception {
    var lines = run(5, storage).ok().out().lines().toList();
    require(lines.size() == moves.length, "incomplete transfer table");
    for (int i = 0; i < moves.length; i++) {
      var p = lines.get(i).split(" ");
      require(p.length == 2, "invalid transfer output");
      moves[i] = new Move(Integer.parseInt(p[0]), Integer.parseInt(p[1]));
    }
  }

  Move move(int stock, int held) {
    require(stock >= 0 && stock <= 64 && held >= 0 && held <= 64, "outside transfer contract");
    return moves[stock * 65 + held];
  }

  Obj project(Obj row) throws IOException {
    int count = row.s("interaction").equals("contend") ? 2 : 1;
    int[] hand = new int[count], cursor = new int[count];
    hand[0] = CHEST.n("items");
    var observations = new ArrayList<>();
    int chest = 0;
    for (int stage = 0; stage < 7; stage++) {
      for (int i = 0; i < count; i++) {
        if (stage == 1) {
          var r = move(hand[i], cursor[i]);
          hand[i] = r.stock;
          cursor[i] = r.held;
        }
        if (stage == 2 && i == 0) {
          var r = move(cursor[i], chest);
          cursor[i] = r.stock;
          chest = r.held;
        }
        if (stage == 4 || stage == 6 && i == 0) {
          var r = move(chest, cursor[i]);
          chest = r.stock;
          cursor[i] = r.held;
        }
        if (stage == 5) {
          var r = move(cursor[i], hand[i]);
          cursor[i] = r.stock;
          hand[i] = r.held;
        }
      }
      var point = new ArrayList<>();
      for (int i = 0; i < (stage < 3 ? 1 : count); i++) point.add(List.of(hand[i], cursor[i]));
      observations.add(point);
    }
    return obj("axes", row, "script", key(row), "observations", observations);
  }

  static String stack(int n) {
    require(n >= 0 && n <= 64, "transfer outside stack limit");
    return n == 0 ? "-" : "4:" + n + ":0";
  }

  static Obj frame(int tick, List<String> chest, Map<String, List<String>> players) {
    var snapshot = obj();
    players.forEach((k, v) -> snapshot.put(k, List.copyOf(v)));
    return obj("tick", tick, "chest", List.copyOf(chest), "players", snapshot);
  }

  Obj play(Path slots, String script, String fault) throws Exception {
    List<String> chest = new ArrayList<>(Collections.nCopies(27, "-"));
    var players = new LinkedHashMap<String, List<String>>();
    var frames = new ArrayList<>();
    boolean edge = false;
    for (var line : script.lines().toList()) {
      if (!line.startsWith("@ ")) continue;
      var p = line.split(" ");
      int tick = Integer.parseInt(p[1]);
      var actors = p[3].equals("0..1") ? cmd("0", "1") : cmd(p[3]);
      switch (p[2]) {
        case "login" ->
            actors.forEach(a -> players.put(a, new ArrayList<>(Collections.nCopies(41, "-"))));
        case "eof" -> players.remove(p[3]);
        case "tp" -> edge = ((int) Double.parseDouble(p[4]) + 1) % 16 == 0;
        case "pitem" ->
            players
                .get(p[3])
                .set(0, String.join(":", Arrays.copyOfRange(p, p.length - 3, p.length)));
        case "chat" -> {
          if (p[4].equals("/save-all") && fault.equals("loss")) Collections.fill(chest, "-");
        }
        case "click" -> {
          require(
              p.length == 7
                  && p[5].equals("0")
                  && p[6].equals("0")
                  && Set.of("54", "0").contains(p[4]),
              "unsupported click");
          if (tick == 30 || tick == 60) frames.add(frame(tick - 1, chest, players));
          if (fault.equals("order") && edge && tick == 60) Collections.reverse(actors);
          String previous = chest.getFirst();
          for (var a : actors) {
            var player = players.get(a);
            if (p[4].equals("54") || tick == 69) {
              var state =
                  Session.step(slots, cmd(chest, player), p[4].equals("54") ? 27 : 0, "left");
              chest = state.subList(0, 27);
              players.put(a, state.subList(27, 68));
            } else if (tick == 60) {
              var r =
                  move(
                      Replay.count(fault.equals("stale") ? previous : chest.getFirst()),
                      Replay.count(player.getLast()));
              chest.set(0, stack(r.stock));
              player.set(40, stack(r.held));
            } else {
              var r = move(Replay.count(player.getLast()), Replay.count(chest.getFirst()));
              player.set(40, stack(r.stock));
              chest.set(0, stack(r.held));
            }
          }
          frames.add(frame(tick, chest, players));
        }
      }
    }
    return obj("script", digest(bytes(script)), "frames", frames);
  }

  public static void main(String[] args) throws Exception {
    var input = (Obj) parse(text(System.in.readAllBytes()));
    var sim = new Handoffs(Path.of(args[0]));
    var out = new ArrayList<>();
    if (input.containsKey("rows")) {
      for (var row : input.rows("rows")) out.add(sim.project(row));
      System.out.println(
          json(
              obj(
                  "schema",
                  1,
                  "game",
                  CHEST.s("game"),
                  "variant",
                  CHEST.s("variant"),
                  "cases",
                  out)));
    } else {
      for (String s : input.strings("scripts"))
        out.add(sim.play(Path.of(args[1]), s, input.s("fault")));
      System.out.println(spaced(out, false));
    }
  }
}
