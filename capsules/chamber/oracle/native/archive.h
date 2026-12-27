/* Compare W2 receipts, script identities and the entire trace, independently. */
#define SERVER "server-simulation"
#define CLIENT "client-simulation"
static T trim(T in) {
  while (*in && isspace((unsigned char)*in))
    in++;
  size_t n = strlen(in);
  while (n && isspace((unsigned char)in[n - 1]))
    n--;
  return slice(in, n);
}
static T evidence_root(void) {
  char *dest = alloc(PATH_MAX);
  need(realpath(env("WL_ARCHIVE"), dest), "missing evidence directory");
  return dest;
}
static J properties(T f) {
  J out = D();
  EACH(line, lines(f)) {
    T x = text(line);
    if (blank(x) || *x == '#')
      continue;
    T sep = strchr(x, '=');
    need(sep, "invalid property");
    T k = slice(x, sep - x);
    need(!get(out, k), "duplicate property");
    set(out, k, S_(sep + 1));
  }
  return out;
}
static J scripts(T dir) {
  J out = A();
  EACH(f, children(dir)) if (suffix(text(f), ".script")) add(out, S_(slice(text(f), strlen(text(f)) - 7)));
  return out;
}
static bool trace_available(T f) { return regular(f) || regular(fmt("%s.gz", f)); }
static bool matches(T script_file, T trace, T expected) {
  T expanded = NULL;
  if (!regular(trace)) {
    expanded = scratch("proof.trace");
    need(!run(L(S_("gzip"), S_("-dc"), S_("--"), S_(fmt("%s.gz", trace))), NULL, NULL, expanded, NULL),
         "incomplete compressed trace");
    trace = expanded;
  }
  T header = fmt("script %s\n", filehash(script_file));
  str b = mapped(trace);
  T p = memchr(b.p, '\n', b.n < 64 ? b.n : 64);
  bool ok = p && (size_t)(b.p + b.n - p - 1) >= strlen(header) && !memcmp(p + 1, header, strlen(header)) &&
            eq(digest(b), expected);
  release(b);
  if (expanded)
    need(!unlink(expanded), "cannot release temporary trace");
  return ok;
}
static T trace_dir(T base, T domain) {
  return path(base, eq(domain, SERVER) ? ".worldline/lockstep" : ".worldline/clientstep");
}
static J archive(void) {
  T base = evidence_root();
  J domains = D(),
    out = O("scope", S_("stored vanilla b1.7.3, Java 1.8.0_514-b01"), "source", S_(base), "domains", domains);
  STRS(name, SERVER, CLIENT) {
    T dir = path(path(base, "evidence/b1.7.3/vanilla"), name), src = trace_dir(base, name),
      rec = path(dir, "receipts/freeze.properties");
    T receipt = eq(name, SERVER) ? "e22afdd3937a971d7a706707f2c7bdbdde3a11780452b0355826f141aed53167"
                                 : "78ecd3bb02c47b6f81f6b96af21d7941ade4ef04929f0aea2b2719b674cde9ed";
    J pin = properties(path(dir, "PIN"));
    need(eq(s(pin, "game"), "b1.7.3") && eq(s(pin, "variant"), "vanilla") && eq(s(pin, "domain"), name) &&
             eq(s(pin, "official.server.sha256"), SERVER_JAR) &&
             eq(s(pin, "official.client.sha256"), CLIENT_JAR) && eq(s(pin, "jdk"), "temurin-1.8.0_514-b01"),
         "wrong vanilla PIN or game JDK");
    need(eq(filehash(rec), receipt), "unreviewed freeze receipt");
    J proof = properties(rec), cases = D(), files = scripts(dir);
    KEY(k, proof) if (prefix(k, "case.")) set(cases, k + 5, get(proof, k));
    need(eq(s(proof, "game.jdk"), s(pin, "jdk") + 8) &&
             eq(s(proof, "evidence.sha256"), s(pin, "evidence.sha256")) &&
             eq(s(proof, "result"), "4/4 MATCH") && size(cases) &&
             size(cases) == integer(s(proof, "cases")) && len(files) == size(cases),
         "incomplete archive");
    J missing = A(), different = A();
    EACH(file, sorted(keys(cases))) {
      T k = text(file), trace = fmt("%s/%s.trace", src, k), side = fmt("%s/%s.sha256", dir, k),
        expected = s(cases, k);
      need(has(files, k), "missing script");
      if (!trace_available(trace) || !regular(side))
        add(missing, file);
      else if (!eq(trim(readfile(side)), expected) || !matches(fmt("%s/%s.script", dir, k), trace, expected))
        add(different, file);
    }
    set(domains, name,
        O("receipt", S_(receipt), "cases", N(size(cases)), "matched",
          N(size(cases) - len(missing) - len(different)), "missing", missing, "different", different));
    if (eq(name, SERVER)) {
      J extra = data("extra-server.evidence.json"), seen = D();
      need(same(field(extra, "oracle"), field(data("chest.evidence.json"), "identity")) &&
               len(get(extra, "cases")) == 6,
           "unknown independent oracle");
      EACH(row, get(extra, "cases")) {
        T f = s(row, "name");
        need(suffix(f, ".script") && !get(seen, f) && eq(filehash(path(dir, f)), s(row, "script")) &&
                 same(field(row, "traces"), copies(4, field(cases, slice(f, strlen(f) - 7)))),
             "inconsistent independent evidence");
        set(seen, f, B(1));
      }
      set(out, "independent_server_cases", N(size(seen)));
    }
    if (len(different))
      result = 1;
    else if (len(missing) && !result)
      result = 2;
  }
  return out;
}
static J manifest(T dir) {
  T f = path(dir, "traces.sha256");
  J out = D();
  if (regular(f))
    EACH(line, lines(f)) {
      J p = words(text(line));
      need(len(p) == 2 && !get(out, strAt(p, 0)), "invalid or duplicate trace");
      set(out, strAt(p, 0), item(p, 1));
    }
  return out;
}
static J inherited(T base, T dir, T domain, T jdk, J seen) {
  J records = manifest(dir), detail = O("recorded", N(size(records)), "linked", N(0), "eligible", N(0));
  T rec = path(dir, "receipts/freeze.properties"), pinfile = path(dir, "PIN");
  if (!regular(rec) || !regular(pinfile)) {
    set(detail, "reason", S_("missing loader PIN or freeze receipt"));
    return detail;
  }
  if (!eq(filehash(rec), eq(domain, SERVER)
                             ? "196bb5c47aa2cea2d1a17a203b9c1a36be2132bcc8b5a624a22a170b54343eba"
                             : "fe2719849af23427983693c997e7086c3270db6473b2dfa30b847de7319da382")) {
    set(detail, "reason", S_("loader receipt awaiting review"));
    return detail;
  }
  J proof = properties(rec), pin = properties(pinfile), missing = A(), changed = A();
  T game = s(proof, "game.jdk");
  need(
      eq(s(pin, "game"), "b1.7.3") && eq(s(pin, "domain"), domain) &&
          eq(s(pin, "variant"), "lazuli-loader") && eq(s(pin, "claim"), "loader-neutral") &&
          eq(s(pin, "evidence.sha256"), s(proof, "evidence.sha256")) &&
          eq(s(pin, "jdk"), fmt("temurin-%s", suffix(game, "-LTS") ? slice(game, strlen(game) - 4) : game)) &&
          size(records) == integer(s(proof, "cases")),
      "inconsistent loader archive");
  bool compatible = eq(s(pin, "jdk"), jdk);
  EACH(k, sorted(keys(records))) {
    T name = text(k), expected = s(records, name);
    need(*name && !name[strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")] &&
             eq(expected, s(proof, fmt("case.%s", name))),
         "unknown or inconsistent loader record");
    T stem = eq(domain, SERVER) && eq(name, "world-only")         ? "m1-world"
             : eq(domain, SERVER) && eq(name, "generated-inputs") ? "m2-inputs"
                                                                  : name;
    T src = fmt("%s/../../vanilla/%s/%s.script", dir, domain, stem),
      trace = fmt("%s/lazuli-loader-%s.trace", trace_dir(base, domain), stem);
    if (!regular(src) || !trace_available(trace))
      add(missing, k);
    else if (!matches(src, trace, expected))
      add(changed, k);
    else
      set(seen, filehash(src), S_(expected));
  }
  set(detail, "jdk", field(pin, "jdk"));
  set(detail, "same_game_jdk", B(compatible));
  set(detail, "linked", N(size(seen)));
  set(detail, "eligible", N(compatible ? size(seen) : 0));
  set(detail, "missing", missing);
  set(detail, "changed", changed);
  return detail;
}
static J pairs_available(J inputs, J mods) {
  T a = strAt(mods, 0), b = strAt(mods, 1), ab = join(mods, "+"), ba = fmt("%s+%s", b, a);
  need(!eq(a, b) && !has(mods, "vanilla") && !has(mods, ""), "choose two different variants");
  if (!get(inputs, ab) && get(inputs, ba))
    ab = ba;
  J out = D(), common = clone(field(inputs, "vanilla"));
  STRS(k, "vanilla", a, b, ab) {
    J found = get(inputs, k);
    set(out, k, N(size(found)));
    EACH(x, keys(common)) if (!get(found, text(x))) json_object_del(common, text(x));
  }
  return O("available", out, "common_inputs", sorted(keys(common)));
}
static J inventory_index(void) {
  T base = evidence_root(), game = path(base, "evidence/b1.7.3"),
    census = path(base, "census/mod-surface/mod-surface-b1.7.3-union.tsv");
  J rows = tsv(census, "evidence_status calling_mods"), states = D(), top = A(), variants = D(), loader = D(),
    jdks = D(), missing = A(), inputs = D();
  int gaps = 0, counted = 0;
  need(len(rows), "no census");
  EACH(r, rows) {
    T k = s(r, "evidence_status");
    set(states, k, N(json_integer_value(get(states, k)) + 1));
    if (prefix(k, "uncovered-")) {
      gaps++;
      I n = integer(s(r, "calling_mods"));
      int i = 0;
      while (i < len(top) && integer(s(at(top, i), "calling_mods")) >= n)
        i++;
      if (i < 5) {
        json_array_insert(top, i, r);
        if (len(top) > 5)
          json_array_remove(top, 5);
      }
    }
  }
  STRS(k, CLIENT, SERVER) set(jdks, k, field(properties(fmt("%s/vanilla/%s/PIN", game, k)), "jdk"));
  EACH(v, children(game)) {
    T name = text(v), variant = path(game, name);
    if (!directory(variant))
      continue;
    J domains = D();
    set(variants, name, domains);
    EACH(domain, children(variant)) {
      T k = text(domain), dir = path(variant, k);
      if (!directory(dir))
        continue;
      J files = scripts(dir), shared = len(files) ? manifest(dir) : D(), seen = D();
      EACH(f, files) {
        T stem = text(f), side = fmt("%s/%s.sha256", dir, stem), saved = json_string_value(get(shared, stem));
        if (regular(side)) {
          T sum = trim(readfile(side));
          need(!saved || eq(sum, saved), "conflicting manifests");
          saved = sum;
        } else if (saved)
          counted++;
        else {
          add(missing, S_(fmt("%s/%s/%s.script", name, k, stem)));
          continue;
        }
        need(hexadecimal(saved), "malformed digest");
        T h = filehash(fmt("%s/%s.script", dir, stem));
        need(!get(seen, h) || eq(s(seen, h), saved), "contradictory outputs");
        set(seen, h, S_(saved));
      }
      if (!len(files) && eq(name, "lazuli-loader") && get(jdks, k)) {
        J info = inherited(base, dir, k, s(jdks, k), seen);
        set(loader, k, info);
        set(domains, k, N(size(seen)));
        if (!truth(get(info, "same_game_jdk")))
          json_object_clear(seen);
      } else
        set(domains, k, N(size(seen)));
      if (!get(inputs, k))
        set(inputs, k, D());
      set(get(inputs, k), name, seen);
    }
  }
  need(num(field(variants, "vanilla"), SERVER) > 0, "missing vanilla server scripts");
  J out =
      O("scope", S_("Worldline 2 b1.7.3 index only"), "variants", variants, "census", S_(filehash(census)),
        "surface_counts", states, "uncovered", N(gaps), "most_requested_gaps", top, "missing_sidecars",
        sorted(missing), "source", S_(base), "loader_records", loader, "shared_manifest_inputs", N(counted),
        "counts", S_("distinct inputs including linked loader records, independent of runtime"),
        "vanilla_jdk", jdks);
  if (flag("mods")) {
    J comparison = D();
    result = 2;
    STRS(k, SERVER, CLIENT) {
      J pair = pairs_available(field(inputs, k), flag("mods"));
      set(comparison, k, pair);
      if (len(get(pair, "common_inputs")))
        result = 0;
    }
    set(out, "comparison", comparison);
  }
  return out;
}
