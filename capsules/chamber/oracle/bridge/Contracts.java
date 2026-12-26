package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.regex.Pattern;

/** Inspect a private snapshot. C declarations and call sites are suggestions only. */
final class Contracts extends Tool {
  final Map<String, List<Obj>> roles = new TreeMap<>();
  final List<Obj> calls = new ArrayList<>(), shared = new ArrayList<>();
  final List<String> indirect = new ArrayList<>();
  final Map<String, byte[]> sources = new HashMap<>();
  final Set<String> files = new TreeSet<>();

  static List<Obj> inner(Obj n) {
    return n.containsKey("inner") ? n.rows("inner") : List.of();
  }

  static Obj loc(Obj n) {
    return (Obj) n.getOrDefault("expansionLoc", n);
  }

  static Obj location(Obj n) {
    return loc((Obj) n.getOrDefault("loc", obj()));
  }

  static boolean kind(Obj n, String k) {
    return k.equals(n.get("kind"));
  }

  static Obj plain(Obj n) {
    while (kind(n, "ImplicitCastExpr") || kind(n, "ParenExpr")) n = inner(n).getFirst();
    return n;
  }

  static List<Obj> params(Obj fn) {
    return inner(fn).stream().filter(n -> kind(n, "ParmVarDecl")).toList();
  }

  static String type(Obj n) {
    return n.o("type").s("qualType");
  }

  static String label(String name) {
    return Pattern.compile("[A-Z]")
        .matcher(name)
        .replaceAll(m -> "+" + m.group().toLowerCase(Locale.ROOT));
  }

  String at(String path, Obj pos) {
    var body = sources.get(path);
    int line = 1, offset = pos.n("offset");
    for (int i = 0; i < offset; i++) if (body[i] == '\n') line++;
    return path + ":" + line;
  }

  record Decl(String module, Obj node) {}

  record Unit(List<Obj> tree, List<Decl> declarations, Set<String> paths) {}

  Unit unit(Temp tmp, String source) throws Exception {
    var r =
        exec(
            tmp.dir,
            null,
            20,
            "clang",
            "-std=gnu11",
            "-x",
            "c",
            "-fsyntax-only",
            "-MMD",
            "-MF",
            "deps",
            "-Xclang",
            "-ast-dump=json",
            source);
    require(
        r.code() == 0,
        source + ": " + r.err().strip().substring(0, Math.min(800, r.err().strip().length())));
    var deps = read(tmp.at("deps")).replace("\\\n", " ").strip().split("\\s+");
    var paths = new HashSet<String>();
    for (int i = 1; i < deps.length; i++) {
      var path = tmp.at(deps[i]).toRealPath();
      require(path.startsWith(tmp.dir), "out of scope header");
      paths.add(tmp.dir.relativize(path).toString());
    }
    files.addAll(paths);
    var tree = ((Obj) parse(r.out())).rows("inner");
    var decls = new ArrayList<Decl>();
    String file = "";
    for (var n : tree) {
      var pos = location(n);
      if (pos.containsKey("file")) file = Path.of(pos.s("file")).normalize().toString();
      if (paths.contains(file) && file.endsWith("/capsule.h") && pos.containsKey("offset"))
        decls.add(new Decl(file.split("/")[0], n));
    }
    return new Unit(tree, decls, paths);
  }

  static final Pattern PORT =
      Pattern.compile("(const )?((?:(?:struct|union) )?\\w+)( \\*(?:const|restrict| )*)?");

  void ports(String owner, List<Decl> declarations) {
    var records = new HashMap<String, String>();
    for (var d : declarations) {
      var n = d.node;
      if (!n.containsKey("name") || n.s("name").isEmpty()) continue;
      String name = n.s("name"), key = "c." + d.module + "." + label(name);
      if (kind(n, "RecordDecl")) records.putIfAbsent(n.s("tagUsed") + " " + name, key);
      if (kind(n, "TypedefDecl")) {
        String t = type(n);
        if (records.containsKey(t) || t.startsWith("struct ") || t.startsWith("union "))
          records.put(name, records.getOrDefault(t, key));
      }
    }
    for (var d : declarations) {
      var n = d.node;
      if (!owner.equals(d.module) || !kind(n, "FunctionDecl")) continue;
      var parameters = params(n);
      for (int i = -1; i < parameters.size(); i++) {
        String param = i < 0 ? "return" : parameters.get(i).getOrDefault("name", "" + i).toString();
        String spelling = i < 0 ? type(n).split("\\(", 2)[0].strip() : type(parameters.get(i));
        var m = PORT.matcher(spelling);
        if (!m.matches() || !records.containsKey(m.group(2)) || i < 0 && m.group(3) != null)
          continue;
        String access = i < 0 || m.group(3) != null && m.group(1) == null ? "writes" : "reads";
        roles
            .computeIfAbsent(records.get(m.group(2)), k -> new ArrayList<>())
            .add(
                obj(
                    "capsule",
                    owner,
                    "access",
                    access,
                    "function",
                    n.s("name"),
                    "parameter",
                    param,
                    "type",
                    spelling,
                    "at",
                    at(owner + "/capsule.h", location(n))));
      }
    }
  }

  void calls(String owner, Unit unit, Set<String> selected) {
    var functions = new HashMap<String, Decl>();
    for (var d : unit.declarations)
      if (kind(d.node, "FunctionDecl")) functions.put(d.node.s("id"), d);
    for (var fn : unit.tree) {
      if (!kind(fn, "FunctionDecl") || location(fn).containsKey("includedFrom")) continue;
      var previous = new HashMap<String, String>();
      var passed = new HashMap<String, Map<String, Obj>>();
      var stack = new ArrayDeque<Obj>();
      stack.push(fn);
      while (!stack.isEmpty()) {
        var n = stack.pop();
        var children = inner(n);
        children.reversed().forEach(stack::push);
        if (kind(n, "CompoundStmt"))
          for (int i = 1; i < children.size(); i++) {
            var a = children.get(i - 1);
            var b = children.get(i);
            if (kind(a, "CallExpr") && kind(b, "CallExpr")) previous.put(b.s("id"), a.s("id"));
          }
        if (!kind(n, "CallExpr")) continue;
        var target = (Obj) plain(children.getFirst()).getOrDefault("referencedDecl", obj());
        var pos = loc(n.o("range").o("begin"));
        String at = at(owner + "/" + owner + ".c", pos);
        if (!kind(target, "FunctionDecl")) {
          indirect.add(at);
          continue;
        }
        var callee = functions.get(target.s("id"));
        if (callee == null || callee.module.equals(owner) || !selected.contains(callee.module))
          continue;
        var site =
            obj(
                "capsule",
                callee.module,
                "function",
                callee.node.s("name"),
                "at",
                at,
                "caller",
                fn.s("name"));
        calls.add(site);
        var before = passed.getOrDefault(previous.get(n.s("id")), Map.of());
        var current = new HashMap<String, Obj>();
        passed.put(n.s("id"), current);
        var ps = params(callee.node);
        for (int i = 0; i < Math.min(children.size() - 1, ps.size()); i++) {
          var p = ps.get(i);
          String t = type(p);
          if (t.chars().filter(c -> c == '*').count() != 1 || t.contains("(") || t.contains("["))
            continue;
          var expr = plain(children.get(i + 1));
          boolean address = "&".equals(expr.get("opcode"));
          if (address) expr = plain(inner(expr).getFirst());
          var variable = (Obj) expr.getOrDefault("referencedDecl", obj());
          if (!kind(variable, "VarDecl") && !kind(variable, "ParmVarDecl")) continue;
          String key = variable.s("id") + address, name = variable.s("name");
          boolean read = Arrays.asList(t.substring(0, t.indexOf('*')).split(" ")).contains("const");
          var point =
              site.copy()
                  .with("parameter", p.get("name"))
                  .with("type", t)
                  .with("access", read ? "reads" : "writes");
          current.put(key, point);
          var first = before.get(key);
          if (first != null
              && !callee.module.equals(first.get("capsule"))
              && first.s("access").equals("writes"))
            shared.add(
                obj(
                    "argument",
                    name,
                    "sites",
                    List.of(first, point),
                    "resource",
                    "buffer."
                        + owner
                        + "."
                        + label(fn.s("name"))
                        + "."
                        + label(name)
                        + "."
                        + pos.n("offset")));
        }
      }
    }
  }

  static String endpoint(Obj p) {
    return json(
        Arrays.asList(p.get("capsule"), p.get("function"), p.get("parameter"), p.get("access")));
  }

  Obj inspect(Path root, Set<String> selected) throws Exception {
    var errors = obj();
    try (var tmp = new Temp()) {
      for (var dir : children(root))
        if (Files.isRegularFile(dir.resolve("capsule.h"))) {
          String path = dir.getFileName() + "/capsule.h";
          Files.createDirectory(tmp.at(dir.getFileName().toString()));
          sources.put(path, Files.readAllBytes(root.resolve(path)));
          Files.write(tmp.at(path), sources.get(path));
        }
      for (var name : new TreeSet<>(selected)) {
        String src = name + "/" + name + ".c";
        if (!sources.containsKey(name + "/capsule.h") || !Files.isRegularFile(root.resolve(src))) {
          errors.put(name, "expected capsule.h and " + name + ".c");
          continue;
        }
        sources.put(src, Files.readAllBytes(root.resolve(src)));
        Files.write(tmp.at(src), sources.get(src));
      }
      for (var name : new TreeSet<>(selected))
        if (!errors.containsKey(name)) {
          String header = name + "/capsule.h";
          Unit u, h;
          try {
            u = unit(tmp, name + "/" + name + ".c");
            h = u.paths.contains(header) ? u : unit(tmp, header);
          } catch (IllegalArgumentException | IOException e) {
            errors.put(name, e.getMessage());
            continue;
          }
          ports(name, h.declarations);
          calls(name, u, selected);
        }
    }
    var index = new HashMap<String, String>();
    roles.forEach((k, v) -> v.forEach(p -> index.put(endpoint(p), k)));
    for (var pair : shared) {
      var sites = pair.rows("sites");
      String a = index.get(endpoint(sites.getFirst())), b = index.get(endpoint(sites.getLast()));
      if (a != null && a.equals(b)) pair.put("resource", a);
      else roles.computeIfAbsent(pair.s("resource"), k -> new ArrayList<>()).addAll(sites);
    }
    var resources = obj();
    var hashes = obj();
    roles.forEach(
        (k, v) -> {
          if (v.stream().map(p -> p.s("capsule")).distinct().count() > 1
              && v.stream().anyMatch(p -> p.s("access").equals("writes"))) resources.put(k, v);
        });
    for (var path : files) hashes.put(path, digest(sources.get(path)));
    return obj(
        "status",
        errors.isEmpty() ? "review required" : OPEN,
        "errors",
        errors,
        "sources",
        hashes,
        "resources",
        resources,
        "calls",
        calls,
        "shared_arguments",
        shared,
        "indirect_calls",
        indirect);
  }

  static Obj review(Obj f) {
    var resources = f.o("resources");
    var signatures = obj();
    var links = new LinkedHashMap<Object, Obj>();
    for (var k : resources.keySet()) {
      var signature = obj();
      for (var mode : List.of("writes", "reads"))
        signature.put(
            mode.equals("writes") ? "may_produce" : "may_read",
            resources.rows(k).stream()
                .filter(p -> p.get("access").equals(mode))
                .map(p -> p.s("capsule"))
                .distinct()
                .sorted()
                .toList());
      signatures.put(k, signature);
    }
    for (var c : f.rows("calls"))
      for (var k : resources.keySet()) {
        String caller = c.s("at").split("/")[0], callee = c.s("capsule");
        var points = resources.rows(k);
        if (points.stream().anyMatch(p -> caller.equals(p.get("capsule")))
            && points.stream()
                .anyMatch(
                    p ->
                        callee.equals(p.get("capsule"))
                            && c.s("function").equals(p.get("function"))))
          links.putIfAbsent(
              List.of(k, caller, callee),
              obj(
                  "resource",
                  k,
                  "caller",
                  caller,
                  "callee",
                  callee,
                  "function",
                  c.s("function"),
                  "at",
                  c.s("at")));
      }
    return obj(
        "status",
        f.s("status"),
        "errors",
        f.o("errors"),
        "shared_arguments",
        f.a("shared_arguments"),
        "related_calls",
        List.copyOf(links.values()),
        "signatures",
        signatures,
        "indirect_calls",
        f.a("indirect_calls").size());
  }
}
