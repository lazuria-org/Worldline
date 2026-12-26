package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

/**
 * The inventory indexes archived work. Only pinned receipts and complete traces count as evidence.
 */
final class Archive extends Tool {
  static final String SERVER = "server-simulation", CLIENT = "client-simulation";
  static final Map<String, String> RECEIPTS =
      Map.of(
          SERVER,
          "e22afdd3937a971d7a706707f2c7bdbdde3a11780452b0355826f141aed53167",
          CLIENT,
          "78ecd3bb02c47b6f81f6b96af21d7941ade4ef04929f0aea2b2719b674cde9ed");

  static Path root() throws IOException {
    return env(System.getenv().getOrDefault("WORLDLINE2_EVIDENCE", "").isEmpty()
            ? "WORLDLINE2"
            : "WORLDLINE2_EVIDENCE")
        .toRealPath();
  }

  static Obj properties(String text) {
    var fields = obj();
    for (var line : text.lines().toList())
      if (!line.isBlank() && !line.startsWith("#")) {
        var pair = line.split("=", 2);
        require(
            pair.length == 2 && fields.put(pair[0], pair[1]) == null,
            "invalid or duplicate property");
      }
    return fields;
  }

  static String stem(Path path) {
    String name = path.getFileName().toString();
    require(name.endsWith(".script"), "expected script");
    return name.substring(0, name.length() - 7);
  }

  static List<Path> scripts(Path dir) throws IOException {
    return children(dir).stream().filter(p -> p.toString().endsWith(".script")).toList();
  }

  static Map<String, String> cases(Path dir, String expected) throws IOException {
    var pin = properties(read(dir.resolve("PIN")));
    var who =
        obj(
            "game",
            "b1.7.3",
            "variant",
            "vanilla",
            "domain",
            dir.getFileName().toString(),
            "official.server.sha256",
            Twins.JAR,
            "official.client.sha256",
            Session.CLIENT,
            "jdk",
            "temurin-1.8.0_514-b01");
    require(pin.entrySet().containsAll(who.entrySet()), "wrong vanilla PIN or game JDK");
    var raw = Files.readAllBytes(dir.resolve("receipts/freeze.properties"));
    require(digest(raw).equals(expected), "unreviewed freeze receipt");
    var receipt = properties(text(raw));
    var cases = new TreeMap<String, String>();
    for (var k : receipt.keySet())
      if (k.startsWith("case.")) cases.put(k.substring(5), receipt.s(k));
    require(
        receipt.s("game.jdk").equals(pin.s("jdk").substring(8))
            && receipt.s("evidence.sha256").equals(pin.s("evidence.sha256"))
            && receipt.s("result").equals("4/4 MATCH")
            && !cases.isEmpty()
            && cases.size() == Integer.parseInt(receipt.s("cases"))
            && cases.keySet().equals(Set.copyOf(scripts(dir).stream().map(Archive::stem).toList())),
        "incomplete archive");
    return cases;
  }

  static boolean matches(Path script, Path proof, Path trace, String expected) throws IOException {
    return read(proof).strip().equals(expected) && matches(script, trace, expected);
  }

  static boolean matches(Path script, Path trace, String expected) throws IOException {
    var sha = sha();
    var header = bytes("script " + hash(script) + "\n");
    try (var in = new BufferedInputStream(Files.newInputStream(trace))) {
      in.mark(160);
      int n = 0;
      while (n++ < 64 && in.read() != '\n') {}
      if (!Arrays.equals(header, in.readNBytes(header.length))) return false;
      in.reset();
      byte[] buf = new byte[1 << 18];
      while ((n = in.read(buf)) > 0) sha.update(buf, 0, n);
    }
    return hex(sha.digest()).equals(expected);
  }

  static int corroborate(Path dir, Map<String, String> cases) throws IOException {
    var known = data("extra-server.evidence.json");
    require(
        known.o("oracle").equals(load(Replay.PIN).o("identity")) && known.a("cases").size() == 6,
        "unknown independent oracle");
    var seen = new HashSet<>();
    for (var row : known.rows("cases")) {
      var name = row.s("name");
      var key = stem(Path.of(name));
      require(
          cases.containsKey(key)
              && seen.add(name)
              && hash(dir.resolve(name)).equals(row.s("script"))
              && row.a("traces").equals(Collections.nCopies(4, cases.get(key))),
          "inconsistent independent evidence");
    }
    return seen.size();
  }

  static Result verify() throws IOException {
    var root = root();
    var domains = obj();
    int code = 0;
    var result =
        obj(
            "scope",
            "stored vanilla b1.7.3, Java 1.8.0_514-b01",
            "source",
            root.toString(),
            "domains",
            domains);
    for (var name : List.of(SERVER, CLIENT)) {
      var dir = root.resolve("evidence/b1.7.3/vanilla/" + name);
      var source = root.resolve(".worldline/" + (name.equals(SERVER) ? "lockstep" : "clientstep"));
      String receipt = RECEIPTS.get(name);
      var cases = cases(dir, receipt);
      var missing = new ArrayList<>();
      var different = new ArrayList<>();
      for (var key : cases.keySet()) {
        var trace = source.resolve(key + ".trace");
        var proof = dir.resolve(key + ".sha256");
        if (!Files.isRegularFile(trace) || !Files.isRegularFile(proof)) missing.add(key);
        else if (!matches(dir.resolve(key + ".script"), proof, trace, cases.get(key)))
          different.add(key);
      }
      domains.put(
          name,
          obj(
              "receipt",
              receipt,
              "cases",
              cases.size(),
              "matched",
              cases.size() - missing.size() - different.size(),
              "missing",
              missing,
              "different",
              different));
      if (name.equals(SERVER)) result.put("independent_server_cases", corroborate(dir, cases));
      if (!different.isEmpty()) code = 1;
      else if (!missing.isEmpty() && code == 0) code = 2;
    }
    return new Result(result, code);
  }

  static Obj paired(Map<String, Set<String>> inputs, List<String> mods) {
    String a = mods.getFirst(), b = mods.getLast(), ab = a + "+" + b;
    require(
        !a.equals(b) && !mods.contains("vanilla") && !mods.contains(""),
        "choose two different variants");
    if (!inputs.containsKey(ab) && inputs.containsKey(b + "+" + a)) ab = b + "+" + a;
    var available = obj();
    var common = new TreeSet<>(inputs.getOrDefault("vanilla", Set.of()));
    for (String k : List.of("vanilla", a, b, ab)) {
      var set = inputs.getOrDefault(k, Set.of());
      common.retainAll(set);
      available.put(k, set.size());
    }
    return obj("available", available, "common_inputs", List.copyOf(common));
  }

  static Map<String, String> shared(Path dir) throws IOException {
    var path = dir.resolve("traces.sha256");
    var values = new HashMap<String, String>();
    if (Files.isRegularFile(path))
      for (String line : Files.readAllLines(path)) {
        var pair = line.strip().split("\\s+");
        require(
            pair.length == 2 && values.put(pair[0], pair[1]) == null, "invalid or duplicate trace");
      }
    return values;
  }

  // W2 keeps unchanged loader scripts in vanilla/. The trace header binds the actual
  // input bytes. A matching file name by itself is never sufficient.
  static final Map<String, String> LOADER_RECEIPTS = Map.of(
      SERVER, "196bb5c47aa2cea2d1a17a203b9c1a36be2132bcc8b5a624a22a170b54343eba",
      CLIENT, "fe2719849af23427983693c997e7086c3270db6473b2dfa30b847de7319da382");

  // The server recorder renames two files but keeps protocol-era identifiers in
  // the receipts. These are the mappings in W2 CrossCheckVariants.checkLoaderNeutralVariants.
  static String loaderStem(String domain, String name) {
    if (!domain.equals(SERVER)) return name;
    return switch (name) {
      case "world-only" -> "m1-world";
      case "generated-inputs" -> "m2-inputs";
      default -> name;
    };
  }

  static Obj inherited(Path root, Path dir, String domain, String vanillaJdk,
      Map<String, String> seen) throws IOException {
    var records = shared(dir);
    var receipt = dir.resolve("receipts/freeze.properties");
    var detail = obj("recorded", records.size(), "linked", 0, "eligible", 0);
    if (!Files.isRegularFile(receipt) || !Files.isRegularFile(dir.resolve("PIN")))
      return detail.with("reason", "missing loader PIN or freeze receipt");
    byte[] raw = Files.readAllBytes(receipt);
    if (!digest(raw).equals(LOADER_RECEIPTS.get(domain)))
      return detail.with("reason", "loader receipt awaiting review");
    var proof = properties(text(raw));
    var pin = properties(read(dir.resolve("PIN")));
    require(pin.s("game").equals("b1.7.3") && pin.s("domain").equals(domain)
        && pin.s("variant").equals("lazuli-loader") && pin.s("claim").equals("loader-neutral")
        && pin.s("evidence.sha256").equals(proof.s("evidence.sha256"))
        && pin.s("jdk").equals("temurin-" + proof.s("game.jdk").replaceFirst("-LTS$", ""))
        && records.size() == Integer.parseInt(proof.s("cases")), "inconsistent loader archive");
    var scripts = dir.resolve("../../vanilla").resolve(domain);
    var traces = root.resolve(".worldline/" + (domain.equals(SERVER) ? "lockstep" : "clientstep"));
    var missing = new TreeSet<String>();
    var changed = new TreeSet<String>();
    boolean compatible = pin.s("jdk").equals(vanillaJdk);
    for (var name : new TreeSet<>(records.keySet())) {
      String expected = records.get(name);
      require(name.matches("[a-zA-Z0-9_.-]+") && expected.equals(proof.s("case." + name)),
          "unknown or inconsistent loader record");
      var file = loaderStem(domain, name);
      var script = scripts.resolve(file + ".script");
      var trace = traces.resolve("lazuli-loader-" + file + ".trace");
      if (!Files.isRegularFile(script) || !Files.isRegularFile(trace)) missing.add(name);
      else if (!matches(script, trace, expected)) changed.add(name);
      else seen.put(hash(script), expected);
    }
    return detail.with("jdk", pin.s("jdk")).with("same_game_jdk", compatible)
        .with("linked", seen.size()).with("eligible", compatible ? seen.size() : 0)
        .with("missing", List.copyOf(missing)).with("changed", List.copyOf(changed));
  }

  static Result inventory(List<String> mods) throws IOException {
    var root = root();
    var game = root.resolve("evidence/b1.7.3");
    var census = root.resolve("census/mod-surface/mod-surface-b1.7.3-union.tsv");
    var rows = Criteria.tsv(census, "evidence_status", "calling_mods");
    require(!rows.isEmpty(), "no census");
    var status = obj();
    for (var r : rows) status.merge(r.s("evidence_status"), 1, (a, b) -> (int) a + (int) b);
    var gaps =
        rows.stream()
            .filter(r -> r.s("evidence_status").startsWith("uncovered-"))
            .sorted(Comparator.comparingInt(r -> -Integer.parseInt(r.s("calling_mods"))))
            .toList();
    var variants = obj();
    var loader = obj();
    var jdks = obj();
    var missing = new ArrayList<String>();
    int count = 0;
    for (var k : List.of(CLIENT, SERVER))
      jdks.put(k, properties(read(game.resolve("vanilla/" + k + "/PIN"))).s("jdk"));
    var inputs = new HashMap<String, Map<String, Set<String>>>();
    for (var variant : children(game))
      if (Files.isDirectory(variant)) {
        String name = variant.getFileName().toString();
        var domains = obj();
        variants.put(name, domains);
        for (var dir : children(variant))
          if (Files.isDirectory(dir)) {
            String key = dir.getFileName().toString();
            var scripts = scripts(dir);
            var shared = scripts.isEmpty() ? Map.<String, String>of() : shared(dir);
            var seen = new HashMap<String, String>();
            for (var p : scripts) {
              String stem = stem(p), v = shared.get(stem);
              var sidecar = dir.resolve(stem + ".sha256");
              if (Files.isRegularFile(sidecar)) {
                String saved = read(sidecar).strip();
                require(v == null || v.equals(saved), "conflicting manifests");
                v = saved;
              } else if (v != null) count++;
              else {
                missing.add(game.relativize(p).toString());
                continue;
              }
              require(v.matches("[a-f0-9]{64}"), "malformed digest");
              String before = seen.put(hash(p), v);
              require(before == null || before.equals(v), "contradictory outputs");
            }
            if (scripts.isEmpty() && name.equals("lazuli-loader") && LOADER_RECEIPTS.containsKey(key)) {
              var details = inherited(root, dir, key, jdks.s(key), seen);
              loader.put(key, details);
              domains.put(key, seen.size());
              if (!Boolean.TRUE.equals(details.get("same_game_jdk"))) seen.clear();
            } else domains.put(key, seen.size());
            inputs.computeIfAbsent(key, x -> new HashMap<>()).put(name, seen.keySet());
          }
      }
    require(variants.o("vanilla").n(SERVER) > 0, "missing vanilla server scripts");
    Collections.sort(missing);
    var result =
        obj(
            "scope",
            "Worldline 2 b1.7.3 index only",
            "variants",
            variants,
            "census",
            hash(census),
            "surface_counts",
            status,
            "uncovered",
            gaps.size(),
            "most_requested_gaps",
            gaps.stream().limit(5).toList(),
            "missing_sidecars",
            missing,
            "source",
            root.toString(),
            "loader_records",
            loader,
            "shared_manifest_inputs",
            count,
            "counts",
            "distinct inputs including linked loader records, independent of runtime",
            "vanilla_jdk",
            jdks);
    boolean matched = mods.isEmpty();
    if (!matched) {
      var comparisons = obj();
      for (var k : List.of(SERVER, CLIENT)) {
        var pair = paired(inputs.get(k), mods);
        matched |= !pair.a("common_inputs").isEmpty();
        comparisons.put(k, pair);
      }
      result.put("comparison", comparisons);
    }
    return new Result(result, matched ? 0 : 2);
  }
}
