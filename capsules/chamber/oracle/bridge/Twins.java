package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.concurrent.*;

class Twins extends Tool {
  static final String JAR = "033a127e4a25a60b038f15369c89305a3d53752242a1cff11ae964954e79ba4d";
  static final Path OFFICIAL = CAPS.resolve("ask/oracle/server-b1.7.3.sh");

  static Path jar() {
    return env("WORLDLINE2").resolve("local/workspaces/b1.7.3/jars/minecraft_server.jar");
  }

  final Path root = env("WORLDLINE2"), java = env("GAME_JDK").resolve("bin/java"), driver;
  final Obj identity;

  Twins() throws Exception {
    require(hash(jar()).equals(JAR), "unexpected server JAR");
    driver =
        children(root.resolve(".worldline/lockstep")).stream()
            .filter(f -> f.getFileName().toString().startsWith("classes-"))
            .max(Comparator.comparingLong(p -> p.toFile().lastModified()))
            .orElseThrow();
    identity = identify();
  }

  Obj identify() throws Exception {
    var h = sha();
    for (String part : List.of("mapped", "mapped-r8", "resources")) {
      try (var files = Files.walk(driver.resolve(part))) {
        var order =
            Comparator.comparing(
                (Path p) -> {
                  StringBuilder key = new StringBuilder();
                  for (Path name : p) key.append(name).append('\0');
                  return key.toString();
                });
        for (var p : files.filter(Files::isRegularFile).sorted(order).toList()) {
          h.update(bytes(driver.relativize(p) + "\0"));
          h.update(sha().digest(Files.readAllBytes(p)));
        }
      }
    }
    return obj(
        "official",
        run(30, "bash", OFFICIAL).ok().out().strip(),
        "mapped",
        hex(h.digest()),
        "jar",
        JAR);
  }

  byte[] trace(String script, boolean mapped) throws Exception {
    try (var t = new Temp()) {
      Path src = Files.writeString(t.at("case.script"), script), out = t.at("trace");
      List<String> command;
      if (mapped) {
        Path policy =
            Files.writeString(
                t.at("lockstep.policy"),
                "lockstep-policy 1\nown " + driver + "/mapped\ngame " + driver + "/mapped-r8\n");
        command =
            cmd(
                java,
                script.lines().anyMatch("low-memory 1"::equals) ? "-Xmx448m" : "-Xmx1g",
                "-XX:+UseSerialGC",
                "-XX:ActiveProcessorCount=1",
                "-XX:CICompilerCount=2",
                "-Djava.awt.headless=true",
                "-javaagent:" + driver + "/lockstep-agent-r8.jar=" + policy,
                "-cp",
                driver.resolve("launcher"),
                "LockstepLauncher",
                driver + "/mapped:" + driver + "/mapped-r8:" + driver + "/resources",
                "MappedLockstepMain",
                src,
                out,
                t.dir);
      } else command = cmd("bash", OFFICIAL, src);
      var result = exec(t.dir, null, 165, command).ok();
      byte[] data = mapped ? Files.readAllBytes(out) : result.stdout();
      verifyTrace(data, script);
      return data;
    }
  }

  static void verifyTrace(byte[] data, String script) {
    var lines = text(data).lines().toList();
    require(
        lines.size() >= 3
            && lines.getFirst().equals("lockstep-trace 2")
            && lines.get(1).equals("script " + digest(bytes(script)))
            && lines.getLast().equals("end " + lines.size()),
        "wrong script or incomplete trace");
  }

  static <T> List<T> parallel(int jobs, List<Callable<T>> tasks) throws Exception {
    require(jobs >= 1 && jobs <= 8, "choose 1 to 8 parallel JVMs");
    try (var pool = Executors.newFixedThreadPool(jobs)) {
      var work = tasks.stream().map(pool::submit).toList();
      List<T> out = new ArrayList<>();
      try {
        for (var f : work) out.add(f.get());
      } finally {
        work.forEach(f -> f.cancel(true));
      }
      return out;
    }
  }

  Result persistence() throws Exception {
    String original = read(HERE.resolve("ChestSave.java"));
    String mapped = "package net.minecraft.src;\n" + original;
    String[][] substitutions = {
      {"gk", "TileEntityChest"},
      {"iq ", "NBTTagCompound "},
      {"new iq()", "new NBTTagCompound()"},
      {"fy ", "ItemStack "},
      {"new fy(", "new ItemStack("},
      {"chest.a(0,", "chest.setInventorySlotContents(0,"},
      {"chest.a(26,", "chest.setInventorySlotContents(26,"},
      {"chest.a()", "chest.getSizeInventory()"},
      {"chest.b(tag)", "chest.writeToNBT(tag)"},
      {"chest.a(tag)", "chest.readFromNBT(tag)"},
      {"chest.d_(", "chest.getStackInSlot("},
      {"item.c ", "item.itemID "},
      {"item.a)", "item.stackSize)"},
      {"tag.a(out)", "tag.writeTagContents(out)"},
      {"tag.a(in)", "tag.readTagContents(in)"}
    };
    for (var pair : substitutions) mapped = mapped.replace(pair[0], pair[1]);
    var answers = new ArrayList<List<String>>();
    try (var t = new Temp()) {
      var runs = new ArrayList<List<String>>();
      for (boolean m : List.of(false, true)) {
        var dir = Files.createDirectory(t.at(m ? "mapped" : "official"));
        var source = Files.writeString(dir.resolve("ChestSave.java"), m ? mapped : original);
        var cp = m ? driver.resolve("mapped-r8") : jar();
        run(30, java.resolveSibling("javac"), "-proc:none", "-cp", cp, "-d", dir, source).ok();
        runs.add(cmd(java, "-cp", dir + ":" + cp, m ? "net.minecraft.src.ChestSave" : "ChestSave"));
      }
      for (var writer : runs) {
        var tile = t.at("tile.nbt");
        exec(t.dir, null, 20, writer, "save", tile).ok();
        for (var reader : runs)
          answers.add(exec(t.dir, null, 20, reader, "load", tile).ok().out().lines().toList());
        Files.delete(tile);
      }
    }
    return new Result(
        obj(
            "scope",
            "chest NBT between fresh JVMs, slot, id and count",
            "results",
            answers,
            "identity",
            identity,
            "adapter",
            digest(bytes(original + mapped))),
        answers.stream().allMatch(List.of("0 4 5", "26 4 1")::equals) ? 0 : 1);
  }
}
