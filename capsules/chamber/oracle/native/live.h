/* Per-question scratch and a bounded process pool. The game always starts in a fresh VM. */
static T official_script(void) { return path(root, "capsules/ask/oracle/server-b1.7.3.sh"); }
static T game_java(void) { return path(env("GAME_JDK"), "bin/java"); }
static T game_jar(void) {
  return path(env("WORLDLINE2"), "local/workspaces/b1.7.3/jars/minecraft_server.jar");
}
static T driver_path(void) {
  T dir = path(env("WORLDLINE2"), ".worldline/lockstep"), best = NULL;
  struct timespec latest = {0};
  EACH(v, children(dir)) if (prefix(text(v), "classes-")) {
    T p = path(dir, text(v));
    struct stat st;
    need(!stat(p, &st), p);
    struct timespec m = st.st_mtim;
    if (!best || m.tv_sec > latest.tv_sec || (m.tv_sec == latest.tv_sec && m.tv_nsec > latest.tv_nsec)) {
      best = p;
      latest = m;
    }
  }
  need(best, "build lockstep first");
  return best;
}
static void walk_files(T dir, T rel, J out, T ext, int depth) {
  need(depth < 48, "deep file tree");
  EACH(v, children(path(dir, rel))) {
    T name = path(rel, text(v)), p = path(dir, name);
    if (directory(p))
      walk_files(dir, name, out, ext, depth + 1);
    else if (regular(p) && suffix(name, ext))
      add(out, S_(name));
  }
}
static void append_bytes(void *dst, T hex) {
  unsigned char *out = dst;
  for (int i = 0; i < 32; i++) {
    unsigned n;
    need(sscanf(hex + i * 2, "%2x", &n) == 1, "invalid digest");
    out[i] = (unsigned char)n;
  }
}
static J identify(void) {
  need(eq(filehash(game_jar()), SERVER_JAR), "unexpected server JAR");
  T driver = driver_path();
  J files = A();
  STRS(part, "mapped", "mapped-r8", "resources") walk_files(driver, part, files, "", 0);
  size_t n = 0;
  EACH(f, files) n += strlen(text(f)) + 33;
  char *bytes = alloc(n), *p = bytes;
  EACH(f, files) {
    p = stpcpy(p, text(f)) + 1;
    append_bytes(p, filehash(path(driver, text(f))));
    p += 32;
  }
  T off = trim(capture(L(S_("timeout"), S_("30"), S_("bash"), S_(official_script()))));
  return O("official", S_(off), "mapped", S_(digest((str){bytes, n})), "jar", S_(SERVER_JAR));
}
static void put_text(T f, T value) {
  FILE *out = create(f);
  fputs(value, out);
  finish(out);
}
static T make_room(T label_) {
  T dir = scratch(label_);
  need(!mkdir(dir, 0700), dir);
  return dir;
}
typedef J (*task_fn)(int, T, J);
static J parallel(int jobs, int n, J input, task_fn action) {
  J targets = A();
  int active = 0, next = 0;
  bool error = false;
  while (active || (!error && next < n)) {
    while (!error && active < jobs && next < n) {
      T dir = make_room("trial"), out = path(dir, "record.json");
      add(targets, S_(out));
      pid_t pid = fork();
      if (pid < 0) {
        error = true;
        break;
      }
      if (!pid) {
        tmp = dir;
        J v = action(next, dir, input);
        publish(out, v);
        _exit(0);
      }
      active++;
      next++;
    }
    if (active) {
      int st;
      pid_t pid;
      do
        pid = wait(&st);
      while (pid < 0 && errno == EINTR);
      need(pid > 0, "lost worker");
      active--;
      if (!WIFEXITED(st) || WEXITSTATUS(st))
        error = true;
    }
  }
  need(!error && next == n, "incomplete experiment");
  J out = A();
  EACH(v, targets) add(out, load(text(v)));
  return out;
}
static J launcher(T dir, T driver, T body, T cp, T mainclass, T timeout_) {
  J cmd = L(S_("timeout"), S_(timeout_), S_(game_java()),
            S_(strstr(body, "\nlow-memory 1\n") ? "-Xmx448m" : "-Xmx1g"), S_("-XX:+UseSerialGC"),
            S_("-XX:ActiveProcessorCount=1"), S_("-XX:CICompilerCount=2"), S_("-Djava.awt.headless=true"),
            S_(fmt("-javaagent:%s/lockstep-agent-r8.jar=%s/lockstep.policy", driver, dir)), S_("-cp"),
            S_(path(driver, "launcher")), S_("LockstepLauncher"), S_(cp), S_(mainclass),
            S_(path(dir, "input")), S_(path(dir, "trace")), S_(dir));
  return cmd;
}
static J fields_line(T line) {
  J obj = D();
  EACH(x, words(line)) {
    T p = strchr(text(x), '=');
    if (p)
      set(obj, slice(text(x), p - text(x)), S_(p + 1));
  }
  return obj;
}
static J trace_lines(T file, T body, int version) {
  J a = lines(file);
  need(len(a) >= 3 && eq(strAt(a, 0), fmt("lockstep-trace %d", version)) &&
           eq(strAt(a, 1), fmt("script %s", hash(body))) && eq(strAt(a, len(a) - 1), fmt("end %d", len(a))),
       "wrong script or incomplete trace");
  return a;
}
static J observations(J lines_, J row) {
  J players = D(), actions = D();
  int tick = 0;
  EACH(v, lines_) {
    T line = text(v);
    if (prefix(line, "t "))
      need(++tick == integer(strAt(words(line), 1)), "missing tick");
    if (prefix(line, "i "))
      set(actions, fmt("%d %s", tick, line + 2), B(1));
    if (prefix(line, "p ")) {
      J a = words(line);
      if (eq(strAt(a, 3), "play")) {
        T key = fmt("%d/%s", tick, strAt(a, 1));
        need(!get(players, key), "duplicate observation");
        set(players, key, fields_line(line));
      }
    }
  }
  int reader = eq(s(row, "interaction"), "drop-link"), win = reader ? 1 : 2;
  J viewers = contend(row) ? L(N(0), N(1)) : L(N(reader));
  J required = L(S_(fmt("14 set %lld 101 25 54 0 1", num(row, "x"))), S_("30 click 0 w1 54 0 0 1"),
                 S_(fmt("%lld click 0 w1 0 0 0 1", num(row, "deposit"))),
                 S_(fmt("69 click %d w%d 0 0 0 1", reader, win)));
  if (reader) {
    add(required, S_("35 eof 0 1"));
    add(required, S_("39 login 1 actor 1 1"));
  }
  if (eq(s(row, "storage"), "save"))
    add(required, S_(fmt("50 chat %d /save-all 1", reader)));
  EACH(v, viewers) {
    add(required, S_(fmt("60 click %lld w%d 0 0 0 1", number(v), win)));
    add(required, S_(fmt("65 click %lld w%d 54 0 0 1", number(v), win)));
  }
  need(tick == num(chest, "ticks"), "incomplete ticks");
  EACH(v, required) need(get(actions, text(v)), text(v));
  J values = A(), ticks = L(N(29), N(30), get(row, "deposit"), N(59), N(60), N(65), N(69));
  EACH(t, ticks) {
    J point_ = A();
    EACH(v, ti < 3 ? L(N(0)) : viewers) {
      J p = field(players, fmt("%lld/%lld", number(t), number(v))), hot = split(s(p, "hot"), ",");
      need(len(hot) == 9 && !eq(s(p, "cwin"), "0") && prefix(s(p, "win"), fmt("%s:", s(p, "cwin"))),
           "missing window");
      int held = 0;
      EACH(stack_, hot) held += stack_count(text(stack_), true);
      add(point_, pair(held, stack_count(s(p, "cursor"), true)));
    }
    add(values, point_);
  }
  return values;
}
static J ask_trial(int i, T dir, J inputs) {
  J r = item(field(inputs, "rows"), i / 4);
  T body = script(r), file = path(dir, "input"), out = path(dir, "trace"), driver = s(inputs, "driver");
  put_text(file, body);
  J cmd;
  if (i % 2) {
    put_text(path(dir, "lockstep.policy"),
             fmt("lockstep-policy 1\nown %s/mapped\ngame %s/mapped-r8\n", driver, driver));
    cmd = launcher(dir, driver, body, fmt("%s/mapped:%s/mapped-r8:%s/resources", driver, driver, driver),
                   "MappedLockstepMain", "165");
  } else
    cmd = L(S_("timeout"), S_("165"), S_("bash"), S_(official_script()), S_(file));
  need(!run(cmd, dir, NULL, i % 2 ? "/dev/null" : out, path(dir, "log")), "game process failed");
  J trace = trace_lines(out, body, 2);
  return O("trace", S_(filehash(out)), "observations", observations(trace, r));
}
static J capture_rows(J rows) {
  J id = identify(), input = O("driver", S_(driver_path()), "rows", rows);
  J runs = parallel(count("jobs", 4), len(rows) * 4, input, ask_trial), cases = A();
  EACH(r, rows) {
    J traces = A(), first = item(runs, ri * 4);
    for (int n = 0; n < 4; n++) {
      J t = item(runs, ri * 4 + n);
      need(same(t, first), "twins or repeats disagree");
      add(traces, field(t, "trace"));
    }
    add(cases, O("axes", r, "script", S_(script_key(r)), "traces", traces, "observations",
                 field(first, "observations")));
  }
  need(same(id, identify()), "driver changed during capture");
  return suite(id, cases);
}
static J echo_command(void) {
  J rows = selection();
  if (flag("plant"))
    return regression();
  if (flag("candidate"))
    return evaluate(optional("candidate"), NULL);
  need(flag("live") || (!flag("out") && !flag("all") && !count("sample", 0)),
       "extra cases and evidence export require --live");
  J fresh = flag("live") ? capture_rows(rows) : NULL, out = replay(fresh, rows);
  if (flag("out") && !result)
    publish(opt("out", ""), fresh);
  return out;
}
static J doctor(void) {
  J req = D(), environment = D();
  T jdk = env("JAVA_HOME");
  STRS(k, "bash", "clang", "gcc", "git", "flock", "sha256sum") {
    T found = NULL;
    EACH(d, split(env("PATH"), ":")) {
      T f = path(text(d), k);
      if (!found && !access(f, X_OK))
        found = f;
    }
    set(req, k, found ? S_(found) : Z);
  }
  STRS(k, "java", "javac", "capc") {
    T f = eq(k, "capc") ? path(cap, "capc") : path(path(jdk, "bin"), k);
    set(req, k, access(f, X_OK) ? Z : S_(f));
  }
  set(req, "ram", access("/dev/shm", W_OK | X_OK) ? Z : S_("/dev/shm"));
  STRS(k, "GAME_JDK", "WORLDLINE2", "WORLDLINE2_EVIDENCE", "JAVA_HOME")
  set(environment, k, getenv(k) ? S_(getenv(k)) : Z);
  T release = s(properties(path(jdk, "release")), "JAVA_RUNTIME_VERSION");
  J out = O("required", req, "environment", environment, "tools", S_(replace(release, "\"", "")));
  KEY(k, req) if (get(req, k) == Z) result = 2;
  if (flag("live")) {
    J id = identify();
    set(out, "oracle", id);
    if (!same(id, get(data("chest.evidence.json"), "identity"))) {
      set(out, "live", S_("identity changed"));
      result = 2;
    }
  }
  return out;
}
