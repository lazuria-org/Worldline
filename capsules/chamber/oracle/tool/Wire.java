package wl;

import java.io.*;
import java.net.*;
import java.nio.file.*;
import java.util.*;
import java.util.concurrent.TimeUnit;

/** Prepare the pinned pair, then isolate every game run on loopback in a disposable save. */
final class Wire extends Tool {
  final Twins twins;
  final Path steps;
  final Obj identity;
  final Map<String, List<String>> commands = new HashMap<>();

  String fingerprint() throws IOException {
    var files =
        new ArrayList<>(
            List.of(
                steps.resolve("runner/TwinJava.class"),
                HERE.resolve("ChamberClient.java"),
                HERE.resolve("ChamberServer.java")));
    for (String name :
        List.of("server", "wire-sync", "wire-launcher", "wire-headless", "wire-client")) {
      try (var paths = Files.walk(steps.resolve("classes/" + name))) {
        var found =
            paths
                .filter(p -> p.toString().endsWith(".class"))
                .sorted(Comparator.comparing(p -> p.toString().replace('/', '\0')))
                .toList();
        require(!found.isEmpty(), "build clientstep first: " + name);
        files.addAll(found);
      }
    }
    var all = sha();
    for (var path : files) all.update(bytes(hash(path)));
    return hex(all.digest());
  }

  Wire(Temp tmp) throws Exception {
    twins = new Twins();
    steps = twins.root.resolve(".worldline/clientstep");
    var tool = Path.of(System.getProperty("java.home"), "bin/java");
    String version = run(10, tool, "-version").ok().err().lines().findFirst().orElseThrow();
    require(version.contains("\"21."), "wire preparation requires JDK 21");
    identity =
        obj(
            "official",
            twins.identity.s("official"),
            "server",
            Twins.JAR,
            "client",
            Session.CLIENT,
            "wire",
            fingerprint(),
            "tools",
            version,
            "protocol",
            1);
    for (String side : List.of("server", "client")) {
      boolean client = side.equals("client");
      Path original = client ? Twins.jar().resolveSibling("minecraft.jar") : Twins.jar(),
          runtime = tmp.at(side + ".jar");
      require(hash(original).equals(identity.get(side)), "wrong game archive: " + side);
      String asm = "java.base/jdk.internal.org.objectweb.asm", classes = steps + "/classes/";
      exec(
              tmp.dir,
              null,
              90,
              tool,
              "--add-exports",
              asm + "=ALL-UNNAMED",
              "--add-exports",
              asm + ".tree=ALL-UNNAMED",
              "-cp",
              steps + "/runner:" + classes + "wire-launcher",
              "TwinJava",
              "WireRewriter",
              client ? "client" : "all",
              original,
              runtime)
          .ok();
      var out = Files.createDirectory(tmp.at(side));
      String cp =
          out
              + ":"
              + classes
              + (client ? "wire-client" : "server")
              + ":"
              + classes
              + "wire-sync:"
              + classes
              + "wire-headless:"
              + runtime;
      exec(
              tmp.dir,
              null,
              35,
              twins.java.resolveSibling("javac"),
              "-proc:none",
              "-cp",
              cp,
              "-d",
              out,
              HERE.resolve(client ? "ChamberClient.java" : "ChamberServer.java"))
          .ok();
      commands.put(
          side,
          cmd(
              twins.java,
              "-XX:ActiveProcessorCount=1",
              "-XX:+UseSerialGC",
              "-Xmx1g",
              "-Djava.awt.headless=true",
              "-cp",
              cp));
    }
  }

  static void await(Process p, int seconds, int code) throws Exception {
    try {
      require(
          p.waitFor(seconds, TimeUnit.SECONDS) && p.exitValue() == code, "unexpected game exit");
    } finally {
      if (p.isAlive()) stop(p);
    }
  }

  Obj launch(Path world, String phase) throws Exception {
    int game, step;
    var loop = InetAddress.getByName("127.0.0.1");
    try (var g = new ServerSocket(0, 1, loop);
        var s = new ServerSocket(0, 1, loop)) {
      game = g.getLocalPort();
      step = s.getLocalPort();
    }
    Files.writeString(
        world.resolve("server.properties"),
        "server-ip=127.0.0.1\nserver-port="
            + game
            + "\n"
            + "online-mode=false\n"
            + "allow-flight=true\n"
            + "spawn-animals=false\n"
            + "spawn-monsters=false\n"
            + "view-distance=3\n"
            + "allow-nether=true\n"
            + "level-name=world\n");
    Files.writeString(world.resolve("ops.txt"), "WirePlayer\n");
    var server = world.resolve("server.points");
    var client = world.resolve("client.points");
    var log = world.resolve("game.log");
    Files.deleteIfExists(server);
    Files.deleteIfExists(client);
    var p =
        new ProcessBuilder(cmd(commands.get("server"), "ChamberServer", step, phase))
            .directory(world.toFile())
            .redirectErrorStream(true)
            .redirectOutput(log.toFile())
            .start();
    boolean interrupt = phase.equals("interrupt");
    try {
      long until = System.nanoTime() + 90_000_000_000L;
      while (!Files.isRegularFile(server) || Files.size(server) == 0) {
        require(p.isAlive() && System.nanoTime() < until, "server not ready");
        Thread.sleep(50);
      }
      if (interrupt) {
        require(p.isAlive(), "restart already ended");
        p.destroyForcibly();
        await(p, 15, 137);
      } else {
        await(
            new ProcessBuilder(cmd(commands.get("client"), "ChamberClient", step, game, phase))
                .directory(world.toFile())
                .redirectErrorStream(true)
                .redirectOutput(ProcessBuilder.Redirect.appendTo(log.toFile()))
                .start(),
            90,
            0);
        await(p, 40, 0);
      }
    } catch (Exception e) {
      String detail = text(Files.readAllBytes(log));
      throw new IOException(
          phase + ": " + e + "\n" + detail.substring(Math.max(0, detail.length() - 650)), e);
    } finally {
      if (p.isAlive()) {
        stop(p);
        p.waitFor(15, TimeUnit.SECONDS);
      }
    }
    return obj(
        "server",
        Files.readAllLines(server),
        "client",
        interrupt ? List.of() : Files.readAllLines(client));
  }

  static Obj capture() throws Exception {
    try (var t = new Temp()) {
      var wire = new Wire(t);
      var world = Files.createDirectory(t.at("session"));
      exec(world, null, 120, wire.commands.get("server"), "OfficialWireFixture", world).ok();
      var legs = obj();
      for (var phase : Session.LEGS) {
        for (var file : List.of("level.dat", "players/WirePlayer.dat"))
          require(
              Files.isRegularFile(world.resolve("world/" + file)), "missing save before " + phase);
        legs.put(phase, wire.launch(world, phase));
      }
      require(
          wire.fingerprint().equals(wire.identity.get("wire"))
              && wire.twins.identify().equals(wire.twins.identity),
          "driver changed during session");
      return obj("identity", wire.identity, "legs", legs);
    }
  }
}
