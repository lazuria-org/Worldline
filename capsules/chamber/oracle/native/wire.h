/* Test-only loopback pair, using a disposable world. Only the interrupted leg is forcibly stopped. */
#include <arpa/inet.h>
#include <sys/prctl.h>
static T wire_fingerprint(T steps) {
  J files = L(S_(path(steps, "runner/TwinJava.class")), S_(path(here, "ChamberClient.java")),
              S_(path(here, "ChamberServer.java")));
  STRS(k, "server", "wire-sync", "wire-launcher", "wire-headless", "wire-client") {
    J paths = A();
    walk_files(steps, path("classes", k), paths, ".class", 0);
    need(len(paths), "build clientstep first");
    EACH(f, paths) add(files, S_(path(steps, text(f))));
  }
  J hashes = A();
  EACH(f, files) add(hashes, S_(filehash(text(f))));
  return hash(join(hashes, ""));
}
static int loopback(int *port) {
  int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
  struct sockaddr_in addr = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
  socklen_t n = sizeof(addr);
  need(fd >= 0 && !bind(fd, (struct sockaddr *)&addr, n) && !getsockname(fd, (struct sockaddr *)&addr, &n),
       "cannot reserve loopback port");
  *port = ntohs(addr.sin_port);
  return fd;
}
static void overwrite(T f, T value) {
  FILE *out = fopen(f, "w");
  need(out, f);
  fputs(value, out);
  finish(out);
}
static J wire_leg(T world, T phase, J programs) {
  int game, step_port, g = loopback(&game), step_ = loopback(&step_port);
  close(g);
  close(step_);
  overwrite(path(world, "server.properties"),
            fmt("server-ip=127.0.0.1\nserver-port=%d\nonline-mode=false\nallow-flight=true\nspawn-animals="
                "false\nspawn-monsters=false\nview-distance=3\nallow-nether=true\nlevel-name=world\n",
                game));
  overwrite(path(world, "ops.txt"), "WirePlayer\n");
  T server = path(world, "server.points"), client = path(world, "client.points"),
    log = path(world, "game.log");
  need((!unlink(server) || errno == ENOENT) && (!unlink(client) || errno == ENOENT), "stale observations");
  bool interrupt = eq(phase, "interrupt");
  J params = concat(field(programs, "server"), L(S_("ChamberServer"), S_(fmt("%d", step_port)), S_(phase)));
  J cli = concat(words("timeout 90"),
                 concat(field(programs, "client"),
                        L(S_("ChamberClient"), S_(fmt("%d", step_port)), S_(fmt("%d", game)), S_(phase))));
  pid_t parent = getpid(), pid = fork();
  need(pid >= 0, "cannot launch server");
  if (!pid) {
    if (prctl(PR_SET_PDEATHSIG, SIGKILL) || getppid() != parent || chdir(world) ||
        !freopen(log, "w", stdout) || dup2(STDOUT_FILENO, STDERR_FILENO) < 0)
      _exit(125);
    char *v[32] = {0};
    EACH(x, params) v[xi] = (char *)text(x);
    execv(v[0], v);
    _exit(126);
  }
  int st = 0;
  bool ready = false, done = false;
  for (int i = 0; i < 1800; i++) {
    struct stat info;
    if (!stat(server, &info) && info.st_size > 0) {
      ready = true;
      break;
    }
    if (waitpid(pid, &st, WNOHANG) == pid) {
      done = true;
      break;
    }
    usleep(50000);
  }
  bool ok = ready;
  if (ready && !interrupt) {
    ok = !run(cli, world, NULL, path(world, "client.log"), path(world, "client.err"));
    for (int i = 0; ok && i < 800; i++) {
      if (waitpid(pid, &st, WNOHANG) == pid) {
        done = true;
        break;
      }
      usleep(50000);
    }
  }
  if (!done) {
    if (kill(pid, SIGKILL) || waitpid(pid, &st, 0) != pid)
      ok = false;
  }
  ok = ok && (interrupt ? WIFSIGNALED(st) && WTERMSIG(st) == SIGKILL
                        : done && WIFEXITED(st) && WEXITSTATUS(st) == 0);
  if (!ok) {
    T detail = regular(log) ? readfile(log) : "";
    stop(fmt("%s: game process failed\n%s", phase,
             detail + (strlen(detail) > 650 ? strlen(detail) - 650 : 0)));
  }
  return O("server", lines(server), "client", interrupt ? A() : lines(client));
}
static void compile_game(T src, T cp, T out) {
  T source = make_room("driver-src");
  T name = strrchr(src, '/');
  need(name && name[1], "driver source missing");
  put_text(path(source, name + 1), readfile(src));
  J cmd = L(S_("timeout"), S_("40"), S_(path(root, "wl")), S_("playtest"), S_("bake"), S_("game"), S_(source),
            S_(out));
  EACH(x, split(cp, ":")) if (!eq(out, text(x))) add(cmd, x);
  need(!run(cmd, NULL, NULL, NULL, NULL), "game driver compilation failed");
}
static J capture_wire(void) {
  T dir = make_room("wire"), steps = path(env("WORLDLINE2"), ".worldline/clientstep"),
    classes = path(steps, "classes"), tool = path(env("JAVA_HOME"), "bin/java"),
    version = path(dir, "version");
  J twin = identify();
  need(!run(L(S_(tool), S_("-version")), NULL, NULL, NULL, version), "tool JDK missing");
  T v = strAt(lines(version), 0);
  need(strstr(v, "\"21."), "wire preparation requires JDK 21");
  J id = O("official", field(twin, "official"), "server", S_(SERVER_JAR), "client", S_(CLIENT_JAR), "wire",
           S_(wire_fingerprint(steps)), "tools", S_(v), "protocol", N(1)),
    commands_ = D();
  STRS(side, "server", "client") {
    bool client = eq(side, "client");
    T original = client ? path(env("WORLDLINE2"), "local/workspaces/b1.7.3/jars/minecraft.jar") : game_jar();
    T runtime = fmt("%s/%s.jar", dir, side), out = path(dir, side);
    need(eq(filehash(original), s(id, side)) && !mkdir(out, 0700), "wrong game archive");
    J prep = L(S_("timeout"), S_("90"), S_(tool), S_("--add-exports"),
               S_("java.base/jdk.internal.org.objectweb.asm=ALL-UNNAMED"), S_("--add-exports"),
               S_("java.base/jdk.internal.org.objectweb.asm.tree=ALL-UNNAMED"), S_("-cp"),
               S_(fmt("%s/runner:%s/wire-launcher", steps, classes)), S_("TwinJava"), S_("WireRewriter"),
               S_(client ? "client" : "all"), S_(original), S_(runtime));
    need(!run(prep, dir, NULL, "/dev/null", NULL), "wire preparation failed");
    T cp = fmt("%s:%s/%s:%s/wire-sync:%s/wire-headless:%s", out, classes, client ? "wire-client" : "server",
               classes, classes, runtime);
    /* WireRewriter stamps ZIP entries on each launch. Key javac on the actual
     * class names and bytes. The game still receives the fresh, intact JAR. */
    T classdir = make_room("wire-classes");
    need(!run(L(S_("unzip"), S_("-qq"), S_(runtime), S_("*.class"), S_("-d"), S_(classdir)), dir, NULL, NULL,
              NULL),
         "wire classpath failed");
    compile_game(path(here, client ? "ChamberClient.java" : "ChamberServer.java"),
                 replace(cp, runtime, classdir), out);
    set(commands_, side,
        L(S_(game_java()), S_("-XX:ActiveProcessorCount=1"), S_("-XX:+UseSerialGC"), S_("-Xmx1g"),
          S_("-Djava.awt.headless=true"), S_("-cp"), S_(cp)));
  }
  T world = path(dir, "session");
  need(!mkdir(world, 0700), "world creation failed");
  need(!run(concat(words("timeout 120"),
                   concat(field(commands_, "server"), L(S_("OfficialWireFixture"), S_(world)))),
            world, NULL, "/dev/null", NULL),
       "wire fixture failed");
  J legs = D();
  STRS(phase, "deposit", "interrupt", "withdraw", "verify") {
    STRS(f, "level.dat", "players/WirePlayer.dat")
    need(regular(path(path(world, "world"), f)), "missing save");
    set(legs, phase, wire_leg(world, phase, commands_));
  }
  need(eq(wire_fingerprint(steps), s(id, "wire")) && same(identify(), twin), "driver changed during session");
  return O("identity", id, "legs", legs);
}
static J session_command(bool live) {
  J pinned = data("inventory.evidence.json");
  if (!live)
    return wire_grade(pinned, false);
  wire_legs(pinned);
  J a = capture_wire(), b = capture_wire();
  need(same(a, b), "wire repeats disagree");
  J observed = O("session", a, "runs", copies(2, S_(hash(dump(a, JSON_SORT_KEYS)))));
  J report = wire_grade(observed, true);
  need(same(field(a, "identity"), get(get(pinned, "session"), "identity")), "wire identity changed");
  if (!same(observed, pinned)) {
    result = 1;
    set(report, "disagreement", S_("wire evidence changed"));
  }
  return report;
}
static J persistence(void) {
  T driver = driver_path(), original = readfile(path(here, "ChestSave.java")),
    mapped_ = fmt("package net.minecraft.src;\n%s", original);
  J id = identify(),
    replacements =
        O("gk", S_("TileEntityChest"), "iq ", S_("NBTTagCompound "), "new iq()", S_("new NBTTagCompound()"),
          "fy ", S_("ItemStack "), "new fy(", S_("new ItemStack("), "chest.a(0,",
          S_("chest.setInventorySlotContents(0,"), "chest.a(26,", S_("chest.setInventorySlotContents(26,"),
          "chest.a()", S_("chest.getSizeInventory()"), "chest.b(tag)", S_("chest.writeToNBT(tag)"),
          "chest.a(tag)", S_("chest.readFromNBT(tag)"), "chest.d_(", S_("chest.getStackInSlot("), "item.c ",
          S_("item.itemID "), "item.a)", S_("item.stackSize)"), "tag.a(out)", S_("tag.writeTagContents(out)"),
          "tag.a(in)", S_("tag.readTagContents(in)"));
  KEY(k, replacements) mapped_ = replace(mapped_, k, s(replacements, k));
  J runs = A(), answers = A();
  for (int m = 0; m < 2; m++) {
    T dir = make_room(m ? "mapped" : "official"), src = path(make_room("source"), "ChestSave.java"),
      cp = m ? path(driver, "mapped-r8") : game_jar();
    put_text(src, m ? mapped_ : original);
    compile_game(src, cp, dir);
    add(runs, L(S_("timeout"), S_("20"), S_(game_java()), S_("-cp"), S_(fmt("%s:%s", dir, cp)),
                S_(m ? "net.minecraft.src.ChestSave" : "ChestSave")));
  }
  EACH(w, runs) {
    T tile = scratch("tile.nbt");
    need(!run(concat(w, L(S_("save"), S_(tile))), tmp, NULL, NULL, NULL), "save failed");
    EACH(r, runs) {
      T out = scratch("slots");
      need(!run(concat(r, L(S_("load"), S_(tile))), tmp, NULL, out, NULL), "load failed");
      J answer = lines(out);
      add(answers, answer);
      if (!same(answer, L(S_("0 4 5"), S_("26 4 1"))))
        result = 1;
    }
  }
  return O("scope", S_("chest NBT between fresh JVMs, slot, id and count"), "results", answers, "identity",
           id, "adapter", S_(hash(fmt("%s%s", original, mapped_))));
}
