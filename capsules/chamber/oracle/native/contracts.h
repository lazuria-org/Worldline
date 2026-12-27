/* Read only Clang's syntax tree for a private snapshot of the selected modules. */
static T token(T n) {
  need(*n >= 'a' && *n <= 'z' && n[strspn(n, "abcdefghijklmnopqrstuvwxyz0123456789_.+-")] == 0,
       fmt("invalid name %s", n));
  return n;
}
static J names(J a) {
  J out = D();
  EACH(x, array(a)) {
    T k = token(text(x));
    need(!get(out, k), "duplicate name");
    set(out, k, B(1));
  }
  return sorted(keys(out));
}
static void push(J o, T k, J v) {
  if (!get(o, k))
    set(o, k, A());
  add(get(o, k), v);
}
static J either(J a, J b) { return a ? a : b; }
static T string_or(J n, T k, T alt) { return get(n, k) ? s(n, k) : alt; }
static bool kind(J n, T k) { return eq(string_or(n, "kind", ""), k); }
static J loc(J n) { return either(get(n, "expansionLoc"), n); }
static J position(J n) { return loc(get(n, "loc")); }
static J plain(J n) {
  while (kind(n, "ImplicitCastExpr") || kind(n, "ParenExpr"))
    n = at(get(n, "inner"), 0);
  return n;
}
static J params(J n) {
  J a = A();
  EACH(v, get(n, "inner")) if (kind(v, "ParmVarDecl")) add(a, v);
  return a;
}
static T type_name(J n) { return s(field(n, "type"), "qualType"); }
static T label(T p) {
  char *s0 = alloc(strlen(p) * 2 + 1), *o = s0;
  for (; *p; p++) {
    if (isupper((unsigned char)*p))
      *o++ = '+';
    *o++ = tolower((unsigned char)*p);
  }
  *o = 0;
  return s0;
}
static T where(T file, T body, J pos) {
  I offset = num(pos, "offset");
  need(offset >= 0 && offset <= (I)strlen(body), "invalid source offset");
  int line = 1;
  for (I i = 0; i < offset; i++)
    line += body[i] == '\n';
  return fmt("%s:%d", file, line);
}
static T endpoint(J p) {
  return canonical(
      L(field(p, "capsule"), field(p, "function"), either(get(p, "parameter"), Z), field(p, "access")));
}
typedef struct {
  J roles, calls, shared, indirect, files, errors, selected;
  T dir;
} scan;
typedef struct {
  J tree, decls, paths;
} unit;
static T normal_path(T dir, T name) {
  char out[PATH_MAX];
  if (!realpath(name[0] == '/' ? name : path(dir, name), out) || !prefix(out, dir) || out[strlen(dir)] != '/')
    return "";
  return fmt("%s", out + strlen(dir) + 1);
}
static bool inspect_unit(scan *a, T owner, T src, unit *u) {
  T ast = scratch("ast"), err = scratch("stderr"), dep = scratch("dep");
  J argv = words("timeout 20 clang -std=gnu11 -x c -fsyntax-only -MMD -MF");
  add(argv, S_(dep));
  add(argv, S_("-Xclang"));
  add(argv, S_("-ast-dump=json"));
  add(argv, S_(src));
  if (run(argv, a->dir, NULL, ast, err)) {
    T message = trim(readfile(err));
    set(a->errors, owner, S_(fmt("%s: %.800s", src, message)));
    return false;
  }
  u->paths = D();
  u->decls = A();
  EACH(v, words(replace(readfile(dep), "\\\n", " "))) if (vi) {
    T k = normal_path(a->dir, text(v));
    need(*k, "out of scope header");
    set(u->paths, k, B(1));
    set(a->files, k, B(1));
  }
  u->tree = field(load(ast), "inner");
  unlink(ast);
  T file = "";
  EACH(n, u->tree) {
    J pos = position(n);
    if (get(pos, "file"))
      file = normal_path(a->dir, s(pos, "file"));
    if (*file && get(u->paths, file) && suffix(file, "/capsule.h") && get(pos, "offset"))
      add(u->decls, L(S_(slice(file, strchr(file, '/') - file)), n));
  }
  return true;
}
static void ports(scan *a, T name, unit *u) {
  J records = D();
  T file = path(name, "capsule.h"), body = readfile(path(a->dir, file));
  EACH(d, u->decls) {
    J n = item(d, 1);
    T tag = string_or(n, "name", "");
    if (!*tag)
      continue;
    T key = fmt("c.%s.%s", strAt(d, 0), label(tag));
    if (kind(n, "RecordDecl")) {
      T type = fmt("%s %s", s(n, "tagUsed"), tag);
      if (!get(records, type))
        set(records, type, S_(key));
    }
    if (kind(n, "TypedefDecl")) {
      T type = type_name(n);
      if (get(records, type) || prefix(type, "struct ") || prefix(type, "union "))
        set(records, tag, either(get(records, type), S_(key)));
    }
  }
  EACH(d, u->decls) {
    J n = item(d, 1);
    if (!eq(name, strAt(d, 0)) || !kind(n, "FunctionDecl"))
      continue;
    J ps = params(n);
    for (int i = -1; i < len(ps); i++) {
      T param = i < 0 ? "return" : string_or(at(ps, i), "name", fmt("%d", i));
      T t = i < 0 ? trim(strAt(split(type_name(n), "("), 0)) : type_name(at(ps, i));
      bool constant = prefix(t, "const ");
      T start = constant ? t + 6 : t, star = strstr(start, " *");
      if (star && (i < 0 || strchr(star + 2, '*') || strchr(star, '(') || strchr(star, '[')))
        continue;
      T key = star ? slice(start, star - start) : start;
      J id = get(records, key);
      if (!id)
        continue;
      push(a->roles, text(id),
           O("capsule", S_(name), "access", S_(i < 0 || (star && !constant) ? "writes" : "reads"), "function",
             field(n, "name"), "parameter", S_(param), "type", S_(t), "at",
             S_(where(file, body, position(n)))));
    }
  }
}
typedef struct {
  scan *a;
  T name, file, body;
  J fn, functions, previous, passed;
} calls_context;
static void walk_calls(calls_context *c, J n) {
  J children_ = get(n, "inner");
  if (kind(n, "CompoundStmt"))
    for (int i = 1; i < len(children_); i++) {
      J a = at(children_, i - 1), b = at(children_, i);
      if (kind(a, "CallExpr") && kind(b, "CallExpr"))
        set(c->previous, s(b, "id"), field(a, "id"));
    }
  if (kind(n, "CallExpr")) {
    J target = get(plain(at(children_, 0)), "referencedDecl"), pos = loc(get(get(n, "range"), "begin"));
    T at_ = where(c->file, c->body, pos);
    if (!kind(target, "FunctionDecl"))
      add(c->a->indirect, S_(at_));
    else {
      J decl = get(c->functions, s(target, "id"));
      if (decl && !eq(strAt(decl, 0), c->name) && has(c->a->selected, strAt(decl, 0))) {
        J callee = at(decl, 1), site = O("capsule", at(decl, 0), "function", field(callee, "name"), "at",
                                         S_(at_), "caller", field(c->fn, "name"));
        add(c->a->calls, site);
        T id = s(n, "id");
        J before = get(c->passed, string_or(c->previous, id, "")), current = D();
        set(c->passed, id, current);
        EACH(p, params(callee)) {
          if (pi + 1 >= (size_t)len(children_))
            break;
          T t = type_name(p), star = strchr(t, '*');
          if (!star || strchr(star + 1, '*') || strchr(t, '(') || strchr(t, '['))
            continue;
          J expr = plain(at(children_, pi + 1));
          bool address = eq(string_or(expr, "opcode", ""), "&");
          if (address)
            expr = plain(at(get(expr, "inner"), 0));
          J variable = get(expr, "referencedDecl");
          if (!kind(variable, "VarDecl") && !kind(variable, "ParmVarDecl"))
            continue;
          T key = fmt("%s%d", s(variable, "id"), address);
          J point = clone(site);
          set(point, "parameter", either(get(p, "name"), Z));
          set(point, "type", S_(t));
          set(point, "access", S_(has(words(slice(t, star - t)), "const") ? "reads" : "writes"));
          set(current, key, point);
          J first = get(before, key);
          if (first && !same(field(first, "capsule"), at(decl, 0)) && eq(s(first, "access"), "writes")) {
            T arg = s(variable, "name"),
              resource = fmt("buffer.%s.%s.%s.%lld", c->name, label(s(c->fn, "name")), label(arg),
                             num(pos, "offset"));
            add(c->a->shared, O("argument", S_(arg), "sites", L(first, point), "resource", S_(resource)));
          }
        }
      }
    }
  }
  EACH(child, children_) walk_calls(c, child);
}
static void calls(scan *a, T name, unit *u, T src) {
  J functions = D();
  EACH(d, u->decls) {
    J n = item(d, 1);
    if (kind(n, "FunctionDecl"))
      set(functions, s(n, "id"), d);
  }
  T body = readfile(path(a->dir, src));
  EACH(fn, u->tree) if (kind(fn, "FunctionDecl") && !get(position(fn), "includedFrom")) {
    calls_context c = {a, name, src, body, fn, functions, D(), D()};
    walk_calls(&c, fn);
  }
}
static J inspect(T base, J selected) {
  scan a = {D(), A(), A(), A(), D(), D(), selected, scratch("sources")};
  need(!mkdir(a.dir, 0700), a.dir);
  EACH(v, children(base)) {
    T k = text(v), header = path(k, "capsule.h");
    if (!regular(path(base, header)))
      continue;
    need(!mkdir(path(a.dir, k), 0700), k);
    copy_file(path(base, header), path(a.dir, header));
  }
  EACH(v, selected) {
    T name = text(v), src = fmt("%s/%s.c", name, name);
    if (!regular(path(path(a.dir, name), "capsule.h")) || !regular(path(base, src)))
      set(a.errors, name, S_(fmt("expected capsule.h and %s.c", name)));
    else
      copy_file(path(base, src), path(a.dir, src));
  }
  EACH(v, selected) {
    T name = text(v), src = fmt("%s/%s.c", name, name), header = path(name, "capsule.h");
    if (get(a.errors, name))
      continue;
    unit u, h;
    if (!inspect_unit(&a, name, src, &u))
      continue;
    if (get(u.paths, header))
      h = u;
    else if (!inspect_unit(&a, name, header, &h))
      continue;
    ports(&a, name, &h);
    calls(&a, name, &u, src);
  }
  J index = D(), resources = D(), hashes = D();
  EACH(k, sorted(keys(a.roles))) EACH(p, get(a.roles, text(k))) set(index, endpoint(p), k);
  EACH(pair_, a.shared) {
    J sites = get(pair_, "sites"), x = get(index, endpoint(item(sites, 0))),
      y = get(index, endpoint(item(sites, 1)));
    if (x && same(x, y))
      set(pair_, "resource", x);
    else {
      EACH(site, sites) push(a.roles, s(pair_, "resource"), site);
    }
  }
  EACH(k, sorted(keys(a.roles))) {
    J points = get(a.roles, text(k)), modules = D();
    bool write = false;
    EACH(p, points) {
      set(modules, s(p, "capsule"), B(1));
      if (eq(s(p, "access"), "writes"))
        write = true;
    }
    if (size(modules) > 1 && write)
      set(resources, text(k), points);
  }
  EACH(k, sorted(keys(a.files))) set(hashes, text(k), S_(filehash(path(a.dir, text(k)))));
  return O("status", S_(size(a.errors) ? open_state : "review required"), "errors", a.errors, "sources",
           hashes, "resources", resources, "calls", a.calls, "shared_arguments", a.shared, "indirect_calls",
           a.indirect);
}
static J review(J f) {
  J resources = get(f, "resources"), sig = D(), links = A(), seen = D();
  KEY(k, resources) {
    J signature = D();
    STRS(mode, "writes", "reads") {
      J names_ = A();
      EACH(p, get(resources, k)) if (eq(s(p, "access"), mode)) unique(names_, field(p, "capsule"));
      set(signature, eq(mode, "writes") ? "may_produce" : "may_read", sorted(names_));
    }
    set(sig, k, signature);
  }
  EACH(c, get(f, "calls")) KEY(k, resources) {
    T caller = strAt(split(s(c, "at"), "/"), 0), callee = s(c, "capsule");
    bool from = false, to = false;
    EACH(p, get(resources, k)) {
      if (eq(s(p, "capsule"), caller))
        from = true;
      if (eq(s(p, "capsule"), callee) && same(get(p, "function"), get(c, "function")))
        to = true;
    }
    T key = fmt("%s:%s:%s", k, caller, callee);
    if (from && to && !get(seen, key)) {
      set(seen, key, B(1));
      add(links, O("resource", S_(k), "caller", S_(caller), "callee", S_(callee), "function",
                   field(c, "function"), "at", field(c, "at")));
    }
  }
  return O("status", field(f, "status"), "errors", field(f, "errors"), "shared_arguments",
           field(f, "shared_arguments"), "related_calls", links, "signatures", sig, "indirect_calls",
           N(len(get(f, "indirect_calls"))));
}
