/* Development-only C entry point. The runner JAR remains a local, pinned JVM provider. */
#include "../../chamber/oracle/native/runtime.h"
#include <ftw.h>
#include <sys/file.h>
#define RUNNER "worldline-test-runner-0.3.1.jar"
#define REVIEWED "b48bc1fc3d144f2ea2ea6a9c827d6d12efc3c63e2980b2b741ca49f492d0070b"
static T kit, exe, jdk, staging;
static int discard(const char *f, const struct stat *st, int kind, struct FTW *where) {
  (void)st;
  (void)kind;
  (void)where;
  return remove(f);
}
static void cleanup(void) {
  if (staging)
    nftw(staging, discard, 24, FTW_DEPTH | FTW_PHYS);
}
static T absolute(T p) {
  char *a = alloc(PATH_MAX);
  need(realpath(p, a), p);
  return a;
}
#include "consumer.h"
static T private_dir(void) {
  T cache = getenv("WORLDLINE_CACHE");
  if (!cache || !*cache)
    cache = fmt("/dev/shm/worldline-bytecode-%u", getuid());
  struct stat st;
  need((!mkdir(cache, 0700) || errno == EEXIST) && !lstat(cache, &st) && S_ISDIR(st.st_mode) &&
           st.st_uid == getuid() && !(st.st_mode & 077),
       "expected private bytecode cache");
  return absolute(cache);
}
/* Sorted relative names make identical worktrees share a key. No symbolic links
 * in trees, wildcard classpaths or implicit working-directory dependencies. */
static void tree(T dir, T prefix_, J inventory, J sources, int depth) {
  need(depth <= 64, "too many nested directories");
  EACH(f, children(dir)) {
    T file = path(dir, text(f)), rel = fmt("%s%s", prefix_, text(f));
    struct stat st;
    need(!lstat(file, &st) && !S_ISLNK(st.st_mode), fmt("unsupported path in compile tree: %s", file));
    if (S_ISDIR(st.st_mode)) {
      tree(file, fmt("%s/", rel), inventory, sources, depth + 1);
      continue;
    }
    need(S_ISREG(st.st_mode), "expected regular file");
    if (sources && !suffix(rel, ".java"))
      continue;
    if (sources)
      add(sources, S_(file));
    set(inventory, rel, S_(filehash(file)));
  }
}
static J files(T dir, J sources) {
  J out = D();
  tree(dir, "", out, sources, 0);
  return out;
}
static J inputs(T src, J cp, T mode, J sources) {
  J deps = A(), tools = D();
  EACH(f, cp) {
    T p = text(f);
    need(*p && !strchr(p, ':'), "invalid classpath");
    add(deps, directory(p) ? files(p, NULL) : S_(filehash(p)));
  }
  STRS(k, "release", "bin/java", "bin/javac", "bin/jar") set(tools, k, S_(filehash(path(jdk, k))));
  bool game = eq(mode, "game") || eq(mode, "agent");
  STRS(k, game ? "jre/lib/rt.jar" : "lib/modules", game ? "lib/tools.jar" : "lib/ct.sym") {
    struct stat st;
    need(!stat(path(jdk, k), &st), k);
    set(tools, k,
        S_(fmt("%lu:%lu:%ld:%ld:%ld", st.st_dev, st.st_ino, st.st_size, st.st_ctim.tv_sec,
               st.st_ctim.tv_nsec)));
  }
  STRS(k, "JDK_JAVAC_OPTIONS", "JAVA_TOOL_OPTIONS", "JDK_JAVA_OPTIONS", "_JAVA_OPTIONS")
  need(!getenv(k) || !*getenv(k), "unset implicit JDK flags for cached compilation");
  return O("builder", S_(filehash(exe)), "mode", S_(mode), "jdk", tools, "sources", files(src, sources),
           "classpath", deps);
}
static T key_for(T src, J cp, T mode, J sources) { return hash(canonical(inputs(src, cp, mode, sources))); }
static int bake(int argc, char **argv) {
  need(argc >= 5,
       "usage: playtest bake spec|product|driver|probe|game|agent SOURCES DESTINATION [CLASSPATH ...]");
  T mode = argv[2], src = absolute(argv[3]), dest = argv[4];
  bool spec = eq(mode, "spec"), game = eq(mode, "game") || eq(mode, "agent"),
       probe = eq(mode, "probe") || game;
  if (game)
    jdk = env("GAME_JDK");
  need(spec || probe || eq(mode, "product") || eq(mode, "driver"), "unknown compile mode");
  J cp = A();
  for (int i = 5; i < argc; i++)
    add(cp, S_(absolute(argv[i])));
  T cache = private_dir();
  J sources = A();
  T id = key_for(src, cp, mode, sources);
  need(len(sources), "no Java sources");
  T entry = path(cache, id), receipt = path(entry, "receipt"), classes = path(entry, "classes"),
    jar = path(entry, "output.jar");
  int fd = open(fmt("%s.lock", entry), O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600);
  need(fd >= 0 && !flock(fd, LOCK_EX), "bytecode lock");
  bool hit = directory(entry);
  if (!hit) {
    char *stage = fmt("%s/.build-XXXXXXXX", cache);
    need(mkdtemp(stage), "staging failed");
    staging = stage;
    atexit(cleanup);
    T dir = path(stage, "classes"), artifact = path(stage, "output.jar");
    need(!mkdir(dir, 0700), "class directory failed");
    J cmd = L(S_(path(jdk, "bin/javac")), S_("-proc:none"), S_("-encoding"), S_("UTF-8"));
    if (eq(mode, "agent"))
      add(cmd, S_("-XDignore.symbol.file"));
    if (!probe) {
      add(cmd, S_("--release"));
      add(cmd, S_("8"));
      add(cmd, S_(spec ? "-Xlint:-options" : "-Xlint:all,-options"));
      if (!spec)
        add(cmd, S_("-Werror"));
    }
    add(cmd, S_("-d"));
    add(cmd, S_(dir));
    add(cmd, S_("-classpath"));
    add(cmd, S_(len(cp) ? join(cp, ":") : dir));
    json_array_extend(cmd, sources);
    need(!run(cmd, NULL, NULL, NULL, NULL), "Java compilation failed");
    if (!spec && !probe)
      need(!run(L(S_(path(jdk, "bin/jar")), S_("--create"), S_("--file"), S_(artifact),
                  S_("--date=2020-01-01T00:00:00Z"), S_("-C"), S_(dir), S_(".")),
                NULL, NULL, NULL, NULL),
           "jar failed");
    need(eq(id, key_for(src, cp, mode, A())), "inputs changed while compiling");
    J proof = O("key", S_(id), "classes", files(dir, NULL));
    need(size(field(proof, "classes")), "compiler produced no classes");
    if (!spec && !probe)
      set(proof, "jar", S_(filehash(artifact)));
    publish(path(stage, "receipt"), proof);
    need(!rename(stage, entry), "cannot publish bytecode");
    staging = NULL;
  }

  J proof = load(receipt);
  need(eq(s(proof, "key"), id), "wrong bytecode key");
  if (spec || probe) {
    need(directory(dest) && !len(children(dest)) && same(field(proof, "classes"), files(classes, NULL)),
         "invalid bytecode, remove the damaged cache entry");
    need(!run(L(S_("cp"), S_("-R"), S_("--"), S_(path(classes, ".")), S_(dest)), NULL, NULL, NULL, NULL),
         "cannot materialize classes");
  } else {
    need(eq(filehash(jar), s(proof, "jar")), "cached JAR changed");
    need(!run(L(S_("cp"), S_("--"), S_(jar), S_(dest)), NULL, NULL, NULL, NULL), "cannot materialize JAR");
  }
  need(eq(id, key_for(src, cp, mode, A())), "inputs changed while materializing bytecode");
  if (spec || probe) {
    J recorded = field(proof, "classes");
    KEY(f, recorded) need(eq(s(recorded, f), filehash(path(dest, f))), "class copy changed");
  } else
    need(eq(filehash(dest), s(proof, "jar")), "jar copy changed");
  if (getenv("WL_CACHE_LOG"))
    fprintf(stderr, "bytecode %s %s %s\n", hit ? "hit" : "miss", mode, id);
  close(fd);
  return 0;
}
static int launch(int argc, char **argv) {
  T dist = getenv("PLAYTEST_HOME");
  if (!dist || !*dist)
    dist = path(env("HOME"), ".local/share/playtest/0.3.1");
  T jar = path(dist, RUNNER), java = path(jdk, "bin/java");
  if (!regular(jar) || access(java, X_OK)) {
    fputs("Playtest requires JDK 21 in JAVA_HOME and the 0.3.1 distribution in PLAYTEST_HOME.\n", stderr);
    return 101;
  }
  if (!eq(filehash(jar), REVIEWED)) {
    fputs("Unrecognized Playtest runner. Check the distribution against the reviewed build.\n", stderr);
    return 101;
  }
  if (argc == 2 && (eq(argv[1], "--version") || eq(argv[1], "-v"))) {
    puts("playtest 0.3.1");
    return 0;
  }
  char **opts = alloc((argc + 12) * sizeof(char *));
  int n = 0;
  opts[n++] = (char *)java;
  if (!getenv("WL_NO_BAKE")) {
    opts[n++] = "--add-exports=java.base/jdk.internal.org.objectweb.asm=ALL-UNNAMED";
    opts[n++] = fmt("-javaagent:%s/bytecode.jar=%s", kit, exe);
  }
  opts[n++] = "-cp";
  opts[n++] = (char *)jar;
  opts[n++] = "worldline.cli.SpecRun";
  for (int i = 1; i < argc; i++)
    opts[n++] = argv[i];
  opts[n] = NULL;
  execv(java, opts);
  return 101;
}
/* The pinned runner owns each project's test semantics. Native scheduling
 * keeps project directories separate and preserves every exit in input order. */
static void project(J dirs, J runs, T dir) {
  T d = absolute(dir), config = path(d, "playtest.toml");
  need(directory(d) && regular(config) && !has(dirs, d), "missing or repeated project");
  add(dirs, S_(d));
  add(runs, O("project", S_(d), "config", S_(filehash(config)), "exit", N(101)));
}
static int batch(int argc, char **argv) {
  need(argc >= 4, "usage: playtest batch JOBS [--report NEW.json] PROJECT... | --under DIRECTORY");
  I jobs = integer(argv[2]);
  need(jobs > 0 && jobs <= 8, "choose 1 to 8 workers");
  J dirs = A(), runs = A();
  T report = NULL;
  for (int i = 3; i < argc; i++) {
    T arg = argv[i];
    if (eq(arg, "--report")) {
      need(!report && ++i < argc && !exists(argv[i]), "expected a new report path");
      report = argv[i];
      continue;
    }
    if (eq(arg, "--under")) {
      need(++i < argc, "expected a workspace directory");
      EACH(f, children(argv[i])) {
        T d = path(argv[i], text(f));
        if (regular(path(d, "playtest.toml")))
          project(dirs, runs, d);
      }
      continue;
    }
    project(dirs, runs, arg);
  }
  need(len(dirs), "no Playtest projects");
  int running = 0, rc = 0, next = 0;
  pid_t *pids = alloc(sizeof(pid_t) * len(dirs));
  while (next < len(dirs) || running) {
    while (next < len(dirs) && running < jobs) {
      T d = strAt(dirs, next);
      pid_t pid = fork();
      if (pid < 0) {
        rc = 101;
        next = len(dirs);
        break;
      }
      if (!pid) {
        if (chdir(d))
          _exit(101);
        execl(exe, exe, "test", (char *)NULL);
        _exit(101);
      }
      pids[next++] = pid;
      running++;
    }
    if (!running)
      break;
    int st = 0;
    pid_t done;
    do
      done = wait(&st);
    while (done < 0 && errno == EINTR);
    need(done > 0, "wait failed");
    int code = WIFEXITED(st) ? WEXITSTATUS(st) : 101;
    running--;
    if (code > 101)
      code = 101;
    for (int i = 0; i < next; i++)
      if (pids[i] == done) {
        pids[i] = 0;
        T dir = strAt(dirs, i), config = path(dir, "playtest.toml");
        J r = item(runs, i);
        if (!regular(config) || !eq(s(r, "config"), filehash(config)))
          code = 101;
        set(r, "exit", N(code));
        if (code > rc)
          rc = code;
        fprintf(stderr, "playtest project=%s status=%d\n", dir, code);
      }
  }
  if (report)
    publish(report, O("schema", N(1), "runner", S_(REVIEWED), "exit", N(rc), "projects", runs));
  return rc;
}
int main(int argc, char **argv) {
  mem = arena_new((size_t)1 << 30);
  json_set_alloc_funcs(alloc, keep);
  exe = absolute("/proc/self/exe");
  kit = slice(exe, strrchr(exe, '/') - exe);
  if (suffix(exe, "/wl"))
    return consumer(argc, argv);
  jdk = getenv("JAVA_HOME");
  if (!jdk || !*jdk)
    jdk = path(env("HOME"), ".local/share/jdk/21");
  if (argc > 1 && eq(argv[1], "bake"))
    return bake(argc, argv);
  if (argc > 1 && eq(argv[1], "batch"))
    return batch(argc, argv);
  return launch(argc, argv);
}
