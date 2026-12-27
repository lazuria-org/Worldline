/* Four independent ModLoaderMP arms, two fresh runs per arm. */
static J arm_names(void) { return words("loader a b ab"); }
static J resolve_mod(T entry) {
  J parts = split(entry, "@");
  need(len(parts) == 2 && hexadecimal(strAt(parts, 1)), "invalid mod digest");
  T dir = path(path(env("WORLDLINE2"), "local/mods"), strAt(parts, 1)), file = NULL;
  EACH(v, children(dir)) if (suffix(text(v), ".jar") || suffix(text(v), ".zip")) {
    need(!file, "ambiguous mod archive");
    file = path(dir, text(v));
  }
  need(file && eq(filehash(file), strAt(parts, 1)), "missing or changed archive");
  return O("spec", parts, "archive", S_(file));
}
static J headers_for(J loader, J mods, int mask) {
  J headers = L(S_(fmt("loader %s", join(loader, " "))));
  EACH(m, mods) if (mask & (1 << mi)) add(headers, S_(fmt("mod %s", join(m, " "))));
  return headers;
}
static J recipe_results(J arms) {
  J out = D();
  EACH(name, arm_names()) {
    J first = item(field(arms, text(name)), 0);
    T v = "-";
    EACH(stack_, field(first, "hot")) if (!eq(text(stack_), "-")) {
      need(eq(v, "-"), "ambiguous hotbar");
      v = text(stack_);
    }
    set(out, text(name), S_(v));
  }
  return out;
}
static T conflict(J arms, J names_) {
  J labels = arm_names();
  if (size(arms) != 4)
    return open_state;
  EACH(label_, labels) {
    J pair_ = field(arms, text(label_)), item_ = at(pair_, 0), registry = get(item_, "registry");
    if (len(pair_) != 2 || !same(item_, at(pair_, 1)) || !json_is_object(registry) ||
        size(registry) != __builtin_popcount(label_i))
      return open_state;
    EACH(n, names_) if (((label_i >> ni) & 1) != !!get(registry, text(n))) return open_state;
  }
  J out = recipe_results(arms);
  if (!eq(s(out, "loader"), "-"))
    return open_state;
  EACH(v, names_) {
    T key = text(v), arm = strAt(labels, vi + 1);
    J id = field(get(item(get(arms, arm), 0), "registry"), key);
    J ids = json_is_array(id) ? id : L(id);
    bool found = false;
    EACH(x, ids) if (eq(s(out, arm), fmt("%s:1:0", display(x)))) found = true;
    if (!found || !same(id, get(get(item(get(arms, "ab"), 0), "registry"), key)))
      return open_state;
  }
  return !eq(s(out, "a"), s(out, "b")) && (eq(s(out, "a"), s(out, "ab")) || eq(s(out, "b"), s(out, "ab")))
             ? fail
             : open_state;
}
static J watch_recipe(T f, T body, J headers, J mods) {
  J trace = trace_lines(f, body, 3), seen = A(), reg = D(), ids = D();
  T player = NULL;
  int tick = 0;
  EACH(v, trace) {
    T line = text(v);
    if (prefix(line, "mod ") || prefix(line, "loader "))
      add(seen, v);
    if (prefix(line, "t "))
      need(integer(strAt(words(line), 1)) == ++tick, "missing tick");
    if (tick == 45 && prefix(line, "p 0 probe play ")) {
      need(!player, "duplicate observer");
      player = line;
    }
    if (prefix(line, "r item ")) {
      J parts = words(line);
      EACH(m, mods) {
        T name = strAt(get(m, "spec"), 0);
        if (prefix(strAt(parts, 3), fmt("%s:", name))) {
          I id = integer(strAt(parts, 2));
          if (!get(ids, name))
            set(ids, name, A());
          J list_ = get(ids, name);
          int k = 0;
          while (k < len(list_) && number(at(list_, k)) <= id)
            k++;
          json_array_insert(list_, k, N(id));
        }
      }
    }
  }
  need(same(seen, headers) && tick == 45 && player && has(trace, "i click 0 w1 0 0 1 1"),
       "incomplete recipe");
  EACH(m, mods) {
    T name = strAt(get(m, "spec"), 0);
    J a = field(ids, name);
    set(reg, name, len(a) == 1 ? at(a, 0) : a);
  }
  J fields = fields_line(player);
  need(eq(s(fields, "cursor"), "-"), "unsettled workbench");
  return O("script", S_(hash(body)), "trace", S_(filehash(f)), "registry", reg, "hot",
           inventory(s(fields, "hot"), 9));
}
static J recipe_trial(int i, T dir, J pack) {
  J chosen = A();
  EACH(m, field(pack, "mods")) if ((i / 2) & (1 << mi)) add(chosen, m);
  if (len(chosen) == 2 &&
      strcmp(strAt(get(at(chosen, 0), "spec"), 0), strAt(get(at(chosen, 1), "spec"), 0)) > 0)
    chosen = reverse(chosen);
  T driver = s(pack, "driver"), loader = NULL;
  J policy = L(S_("lockstep-policy 1"), S_(fmt("own %s/official", driver)), S_(fmt("game %s", game_jar())),
               S_("hooks modloadermp")),
    headers = A();
  STRS(k, "mods", "config") need(!mkdir(path(dir, k), 0700), "cannot prepare mod directory");
  EACH(m, concat(L(field(pack, "loader")), chosen)) {
    T input = s(m, "archive"), target = path(mi ? path(dir, "mods") : dir, strrchr(input, '/') + 1);
    copy_file(input, target);
    J spec = field(m, "spec");
    need(eq(filehash(target), strAt(spec, 1)), "archive changed");
    if (!mi)
      loader = target;
    T header = fmt("%s %s", mi ? "mod" : "loader", join(spec, " "));
    add(headers, S_(header));
    add(policy, S_(fmt("%s %s", header, target)));
  }
  need(loader, "missing loader");
  put_text(path(dir, "lockstep.policy"), fmt("%s\n", join(concat(policy, get(pack, "rules")), "\n")));
  T body = replace(s(pack, "script"), "ARCHIVES", join(headers, "\n"));
  put_text(path(dir, "input"), body);
  J cmd = launcher(dir, driver, body, fmt("%s/official:%s:%s", driver, loader, game_jar()),
                   "OfficialLockstepMain", "180");
  need(!run(cmd, dir, NULL, "/dev/null", path(dir, "log")), "recipe probe failed");
  return watch_recipe(path(dir, "trace"), body, headers, chosen);
}
static J experiment(J names_, T pinfile) {
  need(len(names_) == 2 && !same(at(names_, 0), at(names_, 1)), "choose two distinct pinned mods");
  T file = pinfile ? pinfile
                   : path(env("WORLDLINE2"), "evidence/b1.7.3/modloadermp+packdoctor/server-simulation/PIN");
  J id = identify(), pin = properties(file);
  need(eq(s(pin, "game"), "b1.7.3") && eq(s(pin, "domain"), SERVER) &&
           eq(s(pin, "official.server.sha256"), SERVER_JAR) && eq(s(pin, "loader.hooks"), "modloadermp") &&
           eq(s(pin, "loader.launch"), "jar-mod") && !get(pin, "loader.2") &&
           eq(string_or(pin, "mod.config.dir", "-"), "-") && eq(s(pin, "mod.config.sha256"), hash("")),
       "unsupported server PIN");
  J loader = resolve_mod(s(pin, "loader.1")), mods = A(), specs = A(), rules_ = A();
  EACH(v, names_) {
    T name = text(v), entry = NULL;
    need(*name && !name[strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.+-")],
         "invalid mod name");
    KEY(k, pin)
    if (prefix(k, "mod.") && k[4] && !k[4 + strspn(k + 4, "0123456789")] &&
        prefix(s(pin, k), fmt("%s@", name))) {
      need(!entry, "ambiguous mod");
      entry = s(pin, k);
    }
    need(entry, "missing mod");
    J m = resolve_mod(entry);
    add(mods, m);
    add(specs, get(m, "spec"));
  }
  KEY(k, pin) if (prefix(k, "hazard.")) add(rules_, S_(fmt("allow %s", s(pin, k))));
  T script_ = readfile(path(here, "recipe.script")), manifest_ = filehash(file);
  J pack =
      O("loader", loader, "mods", mods, "rules", rules_, "driver", S_(driver_path()), "script", S_(script_));
  J runs = parallel(count("jobs", 4), 8, pack, recipe_trial), arms = D();
  EACH(k, arm_names()) set(arms, text(k), sub(runs, 2 * ki, 2 * ki + 2));
  need(same(id, identify()) && eq(manifest_, filehash(file)), "server driver or PIN changed");
  T state = conflict(arms, names_);
  result = eq(state, fail) ? 1 : 2;
  return O("scope", S_("b1.7.3 official server, ModLoaderMP shared recipe"), "oracle", id, "script",
           S_(hash(script_)), "manifest", S_(manifest_), "loader", field(loader, "spec"), "mods", specs,
           "arms", arms, "compatibility", S_(state), "conflict",
           eq(state, fail) ? S_("one recipe shadows the other") : Z);
}
static J mods_command(void) {
  bool live = flag("live"), calibrate = flag("calibrate");
  if (flag("pair")) {
    need(live && !calibrate, "custom experiments need --live and cannot certify calibration");
    return experiment(flag("pair"), opt("pin", NULL));
  }
  need(!flag("pin"), "use --pin with --pair");
  J ref = data("recipe.evidence.json"), arms = field(ref, "arms"),
    names_ = words("worldline-probe-pd-mlmp-recipe-a-server worldline-probe-pd-mlmp-recipe-b-server"),
    mods = field(ref, "mods");
  T script_ = readfile(path(here, "recipe.script"));
  need(same(field(ref, "oracle"), get(data("chest.evidence.json"), "identity")) &&
           eq(s(ref, "script"), hash(script_)) && len(mods) == 2 && eq(conflict(arms, names_), fail),
       "invalid recipe evidence");
  EACH(m, mods) need(same(item(m, 0), item(names_, mi)), "wrong registered mod");
  EACH(v, arm_names()) {
    J headers = headers_for(field(ref, "loader"), mods, vi), shot = item(field(arms, text(v)), 0);
    need(eq(s(shot, "script"), hash(replace(script_, "ARCHIVES", join(headers, "\n")))) &&
             len(get(shot, "hot")) == 9 && hexadecimal(s(shot, "trace")),
         "invalid recipe trace");
  }
  if (live) {
    J fresh = experiment(names_, NULL);
    STRS(k, "oracle", "script", "manifest", "mods", "loader")
    need(same(field(ref, k), field(fresh, k)), "recipe manifest changed");
    if (!same(arms, get(fresh, "arms"))) {
      result = 1;
      return O("compatibility", get(fresh, "compatibility"), "changed", S_("recipe observations"),
               "observations", get(fresh, "arms"));
    }
  }
  J out =
      O("mode", S_(live ? "live" : "pinned"), "scope", field(ref, "scope"), "results", recipe_results(arms),
        "compatibility", S_(fail), "reason", S_("both inputs register, only one recipe result survives"));
  if (calibrate)
    set(out, "calibration", S_(pass));
  result = calibrate ? 0 : 1;
  return out;
}
