/* Optional JVM boundaries. No dependency on the old Atlas or CLI classes. */
static T atlas_input(T override, T relative) {
  T file = getenv(override);
  return file && *file ? file : path(evidence_root(), relative);
}
static T atlas_probe(bool seed, J params) {
  T dir = atlas_input("WL_ATLAS_DRIVERS", ".worldline/dist/engine");
  T api = path(dir, "worldline-api-1.463.0.jar");
  T provider = path(dir, "worldline-provider-b173-server-lifecycle-1.463.0.jar");
  T cp = api, probe = seed ? "SeedProbe" : "ExtensionProbe";
  T source = path(here, fmt("atlas/%s.java", probe)), classes = scratch("classes");
  T out = scratch("observation"), java = path(env("GAME_JDK"), "bin/java");
  T api_hash = "65ed37856e709a61f4f43013e73315333020c832944b7cf26e71368a8d70edf4";
  T provider_hash = "c8e454298aa0ae56cdca77d1912e3548a9e17321c331d7779fd356c99647e95e";
  need(eq(filehash(api), api_hash), "unreviewed extension API");
  if (seed) {
    need(eq(filehash(provider), provider_hash), "unreviewed server adapter");
    cp = fmt("%s:%s", api, provider);
  }
  need(!mkdir(classes, 0700), "cannot prepare probe");
  J build = L(S_("javac"), S_("-Xlint:-options"), S_("-proc:none"), S_("--release"), S_("8"), S_("-cp"),
              S_(cp), S_("-d"), S_(classes), S_(source));
  need(!run(build, NULL, NULL, "/dev/stderr", NULL), "Atlas probe build failed");
  T extra = getenv("WL_ATLAS_EXTENSION_CP");
  if (!seed && extra && *extra)
    cp = fmt("%s:%s", cp, extra);
  J cmd = L(S_(java), S_("-Xmx768m"), S_("-cp"), S_(fmt("%s:%s", classes, cp)), S_(probe));
  EACH(param, params) add(cmd, param);
  add(cmd, S_(out));
  need(!run(cmd, NULL, NULL, "/dev/stderr", NULL), "Atlas probe failed");
  need(eq(filehash(api), api_hash) && (!seed || eq(filehash(provider), provider_hash)),
       "changed Atlas adapter");
  return out;
}
static void atlas_contribution(J pages, J owners, J refs, J row) {
  need(len(row) == 9, "invalid extension metadata");
  T owner = strAt(row, 0), version = strAt(row, 1), id = strAt(row, 4), title = strAt(row, 5),
    source = strAt(row, 6);
  need(prefix(id, "atlas.") && !get(pages, id) && !strchr(title, '='), "duplicate or invalid extension page");
  T dot = strchr(id + 6, '.');
  need(dot && dot[1], "missing page kind");
  T kind = slice(id + 6, dot - (id + 6));
  need(atlas_in(atlas_kinds, kind), "unknown extension kind");
  J evidence = L(S_("extension-manifest"), S_(source));
  EACH(v, atlas_values(strAt(row, 2))) add(evidence, S_(fmt("requires:%s", text(v))));
  EACH(v, atlas_values(strAt(row, 3))) add(evidence, S_(fmt("provides:%s", text(v))));
  J tags = atlas_values(strAt(row, 7)), relations = atlas_values(strAt(row, 8));
  EACH(v, tags) add(evidence, S_(fmt("extension-tag:%s", text(v))));
  unique(relations, S_("atlas.subsystem.mod-ecosystem"));
  EACH(v, relations) add(refs, v);
  T body = fmt(
      "WORLDLINE-ATLAS/1\nid=%s\nkind=%s\nstatus=OBSERVATIONAL\nartifact=%s@%s\nscope=b1.7.3\nsubject=%s\n"
      "control=extension=%s;version=%s;provenance=%s;extension-tags=%s\ndenominator=0\nevidence=%s\nrefs=%"
      "s\n",
      id, kind, owner, version, title, owner, version, source, join(tags, "+"), join(evidence, ","),
      join(relations, ","));
  set(pages, id, S_(fmt("%ssha256=%s\n", body, hash(body))));
  set(owners, id, S_(owner));
}
static void atlas_extensions(atlas a, T dir) {
  need(directory(dir), "missing extension project");
  J pages = D(), owners = D(), refs = A(), ids = A();
  for (int i = 0; i < a.count; i++)
    set(pages, a.row[i].id, S_(a.row[i].raw));
  if (exists(path(dir, "worldline/extensions"))) {
    T file = atlas_probe(false, L(S_(dir)));
    EACH(line, lines(file)) atlas_contribution(pages, owners, refs, split(text(line), "\t"));
  }
  EACH(ref, refs) need(get(pages, text(ref)), "dangling extension reference");
  J data_ = L(S_(fmt("WORLDLINE-ATLAS-STORE/1\nrecords=%d\n", size(pages))));
  EACH(id, sorted(keys(pages))) {
    add(data_, get(pages, text(id)));
    J owner = get(owners, text(id));
    if (owner)
      unique(ids, owner);
  }
  printf("WORLDLINE_ATLAS_EXTENSIONS=PASS\nextensions=%d\nextension_records=%d\n", len(ids), size(owners));
  EACH(id, ids) printf("extension=%s\n", text(id));
  printf("sha256=%s\n", hash(join(data_, "")));
}
static T atlas_color(int id) {
  return fmt("#%02x%02x%02x", 40 + id * 37 % 200, 40 + id * 61 % 180, 60 + id * 97 % 160);
}
typedef struct {
  unsigned char id, y;
} atlas_column;
static void atlas_page(T dest, I seed, int radius, bool full, str data_) {
  int width = radius * 2 + 1, side = width * 16, step = full ? 1 : 16;
  need(data_.n == 9u + (size_t)(width * width) * (2 + 16 * 16 * 128), "incomplete Atlas capture");
  const unsigned char *p = (const unsigned char *)data_.p;
  uint64_t recorded = 0;
  for (int i = 0; i < 8; i++)
    recorded = (recorded << 8) | *p++;
  need(recorded == (uint64_t)seed && *p++ == radius, "different seed or radius");
  atlas_column *map = alloc(side * side * sizeof(*map));
  int counts[256] = {0};
  bool seen[81] = {false};
  for (int i = 0; i < width * width; i++) {
    int x = *p++, z = *p++;
    need(x < width && z < width && !seen[z * width + x], "unexpected Atlas chunk");
    seen[z * width + x] = true;
    for (int j = 0; j < 256; j++, p += 128) {
      int air = 0;
      while (air < 127 && !p[air])
        air++;
      int column = x * 16 + j % 16;
      map[(z * 16 + j / 16) * side + column] = (atlas_column){p[air], 127 - air};
      if (!(column % step))
        counts[p[air]]++;
    }
  }
  FILE *out = create(dest);
  fprintf(
      out,
      "<!DOCTYPE html>\n<html><head><meta charset=\"utf-8\"><title>Worldline Seed Atlas</title><style>"
      "body{font-family:monospace;background:#111;color:#ddd;margin:24px}"
      "table{border-collapse:collapse;border:1px solid #444}td{width:9px;height:9px}</style></head><body>\n"
      "<h1>Worldline Seed Atlas</h1>\n<p>seed=%lld radius=%d side=%d</p>\n<p>",
      seed, radius, side);
  for (int i = 0; i < 256; i++)
    if (counts[i])
      fprintf(out, "<span style=\"color:%s\">&#9632;</span>%d&times;%d ", atlas_color(i), i, counts[i]);
  fputs("</p>\n<table>\n", out);
  for (int z = 0; z < side; z++) {
    fputs("<tr>", out);
    for (int x = 0; x < side; x += step) {
      atlas_column c = map[z * side + x];
      fprintf(out, "<td title=\"id=%d y=%d\" style=\"background:%s\"></td>", c.id, c.y, atlas_color(c.id));
    }
    fputs("</tr>\n", out);
  }
  fputs("</table>\n</body></html>\n", out);
  finish(out);
}
static void atlas_seed(I seed, I radius, T dest, bool full) {
  need(radius >= 1 && radius <= 4 && !exists(dest), "requires radius 1..4 and a new HTML file");
  T server = atlas_input("WL_ATLAS_SERVER", "local/artifacts/minecraft-b1.7.3-server.jar");
  T pin = "033a127e4a25a60b038f15369c89305a3d53752242a1cff11ae964954e79ba4d";
  need(eq(filehash(server), pin), "unexpected official server");
  T dir = scratch("world");
  need(!mkdir(dir, 0700), "cannot prepare temporary world");
  T obs = atlas_probe(true, L(S_(server), S_(dir), S_(fmt("%lld", seed)), S_(fmt("%lld", radius))));
  need(eq(filehash(server), pin), "server changed");
  str bytes = mapped(obs);
  atlas_page(dest, seed, (int)radius, full, bytes);
  release(bytes);
  printf("WORLDLINE_SEED_ATLAS=PASS\nseed=%lld\nradius=%lld\npage.sha256=%s\n", seed, radius, filehash(dest));
}
