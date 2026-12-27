/* Read the reviewed Worldline 2 interchange format without a JVM. Evidence
 * links describe the original experiment. They never certify a new run. */
#define ATLAS_DIGEST "f3e146a4b41cd77224f8624a24d0af5401261c2769067d6b5222232044053912"
#define ROLES_DIGEST "14c213c0dd9476c3c1f0f0d9dde211a4a7e24099eba8bc71ee95b3407177a027"
static T atlas_kinds[] = {"ecosystem-claim", "coverage-unit", "mapping-set", "hypothesis",
                          "experiment",      "invariant",     "subsystem",   "namespace",
                          "scenario",        "claim",         "boundary",    "loader",
                          "field",           "role",          "api",         NULL};
static T atlas_states[] = {
    "VERIFIED",  "STRONG",         "EXPERIMENTAL", "OBSERVATIONAL",           "PARTIAL", "REJECTED",
    "RETRACTED", "NOT_APPLICABLE", "UNKNOWN",      "NATIVE_NONDETERMINISTIC", NULL};
static T atlas_domains[] = {"simulation", "world",     "actors",    "gameplay",
                            "runtime",    "ecosystem", "knowledge", NULL};
static T atlas_dims[] = {"TESTABILITY", "CONTROL",         "OBSERVABILITY", "ORACLE",
                         "SEMANTIC",    "REPRODUCIBILITY", "DETERMINISM",   NULL};
static const struct {
  T name;
  int domain;
} atlas_systems[] = {{"tick-lifecycle", 0},
                     {"worldgen", 1},
                     {"chunks", 1},
                     {"lighting", 1},
                     {"weather", 0},
                     {"block-ticks", 0},
                     {"fluids", 1},
                     {"entities", 2},
                     {"tile-entities", 2},
                     {"mob-ai", 2},
                     {"player", 2},
                     {"inventory", 3},
                     {"crafting", 3},
                     {"redstone", 0},
                     {"saves", 1},
                     {"dimensions", 1},
                     {"protocol", 4},
                     {"dedicated-server", 4},
                     {"profiling", 4},
                     {"rendering", 4},
                     {"animation", 4},
                     {"lifecycle", 0},
                     {"scheduling", 0},
                     {"gui", 4},
                     {"resources", 4},
                     {"mod-ecosystem", 5},
                     {"mappings", 5},
                     {"stationapi", 5},
                     {NULL, 0}};
typedef struct {
  T raw, id, kind, token, status, artifact, subject, control, certainty;
  J evidence, refs, incoming, links, tags, systems, domains;
  I denominator;
  unsigned mask;
} atlas_row;
typedef struct {
  T bytes;
  J ids;
  int count;
  atlas_row *row;
} atlas;
static atlas_row *lookup_atlas(atlas a, T id) {
  J i = get(a.ids, id);
  need(i, fmt("unknown Atlas ID %s", id));
  return a.row + number(i);
}
static bool atlas_in(T list[], T value) {
  for (int i = 0; list[i]; i++)
    if (eq(list[i], value))
      return true;
  return false;
}
static char *atlas_fold(T value, char old, char replacement) {
  char *out = fmt("%s", value);
  for (char *p = out; *p; p++)
    *p = *p == old ? replacement : tolower((unsigned char)*p);
  return out;
}
static T atlas_next(char **p, T key) {
  T line = strsep(p, "\n");
  need(line && prefix(line, key), "invalid Atlas record");
  return line + strlen(key);
}
static J atlas_values(T value) { return *value ? split(value, ",") : A(); }
static void atlas_read_row(atlas a, int i, char **cursor, size_t offset) {
  char *start = *cursor;
  need(eq(atlas_next(cursor, ""), "WORLDLINE-ATLAS/1"), "unknown record schema");
  atlas_row *r = &a.row[i];
  r->id = atlas_next(cursor, "id=");
  r->kind = atlas_next(cursor, "kind=");
  r->status = atlas_next(cursor, "status=");
  r->artifact = atlas_next(cursor, "artifact=");
  need(eq(atlas_next(cursor, "scope="), "b1.7.3"), "wrong Atlas scope");
  r->subject = atlas_next(cursor, "subject=");
  r->control = atlas_next(cursor, "control=");
  r->denominator = integer(atlas_next(cursor, "denominator="));
  r->evidence = atlas_values(atlas_next(cursor, "evidence="));
  r->refs = atlas_values(atlas_next(cursor, "refs="));
  r->incoming = A();
  r->links = A();
  need(*cursor, "incomplete Atlas record");
  T body = slice(a.bytes + offset, *cursor - start);
  T expected = atlas_next(cursor, "sha256=");
  need(*cursor && eq(hash(body), expected), "changed Atlas record");
  r->raw = slice(a.bytes + offset, *cursor - start);
  need(atlas_in(atlas_kinds, r->kind) && atlas_in(atlas_states, r->status) &&
           prefix(r->id, fmt("atlas.%s.", r->kind)) && (!i || strcmp(a.row[i - 1].id, r->id) < 0) &&
           r->denominator >= 0,
       "invalid or duplicate Atlas record");
  r->token = r->id + 7 + strlen(r->kind);
  r->certainty = eq(r->status, "VERIFIED") ? "VERIFIED"
                 : atlas_in((T[]){"STRONG", "EXPERIMENTAL", "OBSERVATIONAL", "PARTIAL", NULL}, r->status)
                     ? "INFERRED"
                     : "UNKNOWN";
  set(a.ids, r->id, N(i));
}
/* A semantic read/write is not a reference to evidence. Keep the edge sets
 * separate so context traversal does not promote an inferred connection. */
static void atlas_roles(atlas a, T file) {
  need(eq(filehash(file), ROLES_DIGEST), "unreviewed Atlas role edges");
  J seen = D();
  EACH(line, lines(file)) {
    J cols = split(text(line), "\t");
    need(len(cols) == 4, "invalid role edge");
    atlas_row *r = lookup_atlas(a, fmt("atlas.role.%s", strAt(cols, 0)));
    need(!get(seen, r->id), "duplicate role");
    set(seen, r->id, B(1));
    int i = 0;
    STRS(label, "READS", "WRITES", "DEPENDS_ON") {
      T names = strAt(cols, ++i);
      if (eq(names, "-"))
        continue;
      EACH(token_, split(names, ",")) {
        atlas_row *other = lookup_atlas(a, fmt("atlas.boundary.%s", text(token_)));
        unique(r->links, S_(fmt("%s %s %s", r->id, label, other->id)));
        unique(other->links, S_(fmt("%s DEPENDS_ON %s", r->id, other->id)));
      }
    }
  }
  for (int i = 0; i < a.count; i++)
    if (eq(a.row[i].kind, "role"))
      need(get(seen, a.row[i].id), "missing role");
}
static atlas atlas_load(void) {
  T raw = readfile(path(here, "atlas/data.atlas"));
  need(eq(hash(raw), ATLAS_DIGEST), "unreviewed Atlas export");
  char *copy = fmt("%s", raw), *p = copy;
  need(eq(atlas_next(&p, ""), "WORLDLINE-ATLAS-STORE/1"), "unknown Atlas format");
  I count_ = integer(atlas_next(&p, "records="));
  need(count_ > 0 && count_ <= 100000, "invalid Atlas size");
  atlas a = {raw, D(), (int)count_, alloc(count_ * sizeof(atlas_row))};
  memset(a.row, 0, count_ * sizeof(atlas_row));
  // Keep canonical bytes separate from the mutable field views.
  size_t next = p - copy;
  for (int i = 0; i < a.count; i++) {
    need(p && *p, "missing Atlas row");
    char *start = p;
    atlas_read_row(a, i, &p, next);
    next += p - start;
  }
  need(p && !*p, "trailing Atlas rows");
  for (int i = 0; i < a.count; i++) {
    atlas_row *r = a.row + i;
    EACH(id, r->refs) add(lookup_atlas(a, text(id))->incoming, S_(r->id));
  }
  atlas_roles(a, path(here, "atlas/catalog.tsv"));
  return a;
}
static void atlas_tag(atlas_row *r, T prefix_, T name) { add(r->tags, S_(fmt("%s-%s", prefix_, name))); }
static void atlas_tag_row(atlas_row *r) {
  r->tags = A();
  r->domains = A();
  r->systems = A();
  unsigned domains = 0;
  for (int j = 0; atlas_systems[j].name; j++)
    if (r->mask & (1u << j)) {
      add(r->systems, S_(atlas_systems[j].name));
      domains |= 1u << atlas_systems[j].domain;
    }
  if (!domains)
    domains = 1u << 6;
  for (int j = 0; atlas_domains[j]; j++)
    if (domains & (1u << j)) {
      add(r->domains, S_(atlas_domains[j]));
      atlas_tag(r, "domain", atlas_domains[j]);
    }
  EACH(v, r->systems) atlas_tag(r, "subsystem", text(v));
  atlas_tag(r, "category", r->kind);
  atlas_tag(r, "status", atlas_fold(r->status, '_', '-'));
  atlas_tag(r, "certainty", atlas_fold(r->certainty, 0, 0));
  atlas_tag(r, "artifact",
            eq(r->artifact, "minecraft-b1.7.3-client")   ? "client"
            : eq(r->artifact, "minecraft-b1.7.3-server") ? "server"
            : eq(r->artifact, "worldline")               ? "worldline"
                                                         : "external");
  T layer = NULL, surface = NULL;
  EACH(v, split(r->control, ";")) {
    T k = text(v);
    if (prefix(k, "layer="))
      layer = k + 6;
    if (prefix(k, "automation="))
      surface = k + 11;
  }
  if (layer && *layer)
    atlas_tag(r, "layer", atlas_fold(layer, 0, 0));
  if (surface && *surface)
    atlas_tag(r, "surface", atlas_fold(surface, '_', '-'));
}
static void atlas_taxonomy(atlas a) {
  for (int i = 0; i < a.count; i++) {
    atlas_row *r = a.row + i;
    if (!eq(r->kind, "coverage-unit") && !eq(r->kind, "subsystem"))
      continue;
    for (int j = 0; atlas_systems[j].name; j++) {
      T name = atlas_systems[j].name;
      if (eq(r->token, name) || prefix(r->token, fmt("%s.", name)))
        r->mask |= 1u << j;
    }
    need(r->mask, "unknown subsystem");
  }
  // Propagate sets until stable, including cycles between claims.
  bool changed;
  do {
    changed = false;
    for (int i = 0; i < a.count; i++) {
      atlas_row *r = a.row + i;
      unsigned before = r->mask;
      EACH(id, r->refs) r->mask |= lookup_atlas(a, text(id))->mask;
      changed |= before != r->mask;
    }
  } while (changed);
  for (int i = 0; i < a.count; i++)
    atlas_tag_row(a.row + i);
}

static int atlas_total(J counts, T key) { return (int)json_integer_value(get(counts, key)); }
static void atlas_summary(atlas a, T cmd) {
  J kinds = D(), states = D(), tags = D();
  bool status_ = eq(cmd, "status");
  if (!status_)
    atlas_taxonomy(a);
  for (int i = 0; i < a.count; i++) {
    atlas_row *r = a.row + i;
    increment(kinds, r->kind);
    increment(states, r->status);
    EACH(key, r->tags) increment(tags, text(key));
  }
  if (status_) {
    printf("WORLDLINE_ATLAS=PASS\nrecords=%d\n", a.count);
    for (T *k = atlas_kinds; *k; k++)
      printf("%s=%d\n", atlas_fold(*k, '-', '_'), atlas_total(kinds, *k));
    for (T *k = atlas_states; *k; k++)
      printf("%s=%d\n", atlas_fold(*k, 0, 0), atlas_total(states, *k));
    printf("sha256=%s\n", ATLAS_DIGEST);
  } else if (eq(cmd, "tags")) {
    printf("WORLDLINE_ATLAS_TAGS=PASS\nschema=WORLDLINE-ATLAS-TAXONOMY/1\ntags=%d\n", size(tags));
    EACH(t, sorted(keys(tags))) printf("tag=%s\trecords=%d\n", text(t), atlas_total(tags, text(t)));
  } else {
    printf("WORLDLINE_ATLAS_TAXONOMY=PASS\nWORLDLINE-ATLAS-TAXONOMY/1\nrecords=%d\n", a.count);
    for (int i = 0; atlas_domains[i]; i++) {
      T domain = atlas_domains[i];
      printf("domain=%s\trecords=%d\n", domain, atlas_total(tags, fmt("domain-%s", domain)));
      for (int j = 0; atlas_systems[j].name; j++)
        if (atlas_systems[j].domain == i) {
          T name = atlas_systems[j].name;
          printf("subsystem=%s\trecords=%d\n", name, atlas_total(tags, fmt("subsystem-%s", name)));
        }
    }
    for (T *k = atlas_kinds; *k; k++)
      printf("category=%s\trecords=%d\n", *k, atlas_total(kinds, *k));
  }
}
static void atlas_coverage(atlas a) {
  printf("WORLDLINE_ATLAS_COVERAGE=PASS\ndimension");
  for (T *d = atlas_dims; *d; d++)
    printf("\t%s", *d);
  for (int i = 0; atlas_systems[i].name; i++) {
    T name = atlas_systems[i].name;
    printf("\n%s", name);
    for (T *d = atlas_dims; *d; d++) {
      atlas_row *r = lookup_atlas(a, fmt("atlas.coverage-unit.%s.%s", name, *d));
      printf("\t%d/%lld", eq(r->control, "1"), r->denominator);
    }
  }
  puts("\nsource=declared-coverage-unit");
}
static void atlas_sources(atlas_row *r) {
  EACH(e, r->evidence) printf("evidence=%s\n", text(e));
  EACH(ref, r->refs) printf("ref=%s\n", text(ref));
}
static J atlas_edges(atlas_row *r) {
  J edges = A();
  EACH(ref, r->refs) unique(edges, S_(fmt("%s REFS %s", r->id, text(ref))));
  if (eq(r->kind, "hypothesis") && *r->control)
    EACH(ref, r->refs) unique(edges, S_(fmt("%s %s %s", r->id, r->control, text(ref))));
  EACH(src, r->incoming) unique(edges, S_(fmt("%s REFS %s", text(src), r->id)));
  EACH(link, r->links) unique(edges, link);
  return edges;
}
static bool atlas_gap(atlas_row *r) {
  bool unknown = eq(r->status, "UNKNOWN");
  if (eq(r->kind, "experiment")) {
    EACH(v, r->evidence) if (strstr(text(v), "_CYCLE.md")) return false;
    return !strstr(r->id, "symbols-map.");
  }
  return unknown || (eq(r->kind, "boundary") && !*r->control) ||
         (eq(r->kind, "claim") && eq(r->status, "PARTIAL"));
}
static bool atlas_after(T id, I floor) {
  T p = "atlas.experiment.m";
  if (!prefix(id, p))
    return false;
  T token_ = id + strlen(p);
  size_t n = strspn(token_, "0123456789");
  return n && (!token_[n] || token_[n] == '-') && integer(slice(token_, n)) > floor;
}
static void atlas_list(atlas a, T since) {
  J selected = A();
  I floor = 0;
  if (since) {
    T value = trim(since);
    if (*value == 'm' || *value == 'M')
      value++;
    need(*value && !value[strspn(value, "0123456789")], "invalid milestone");
    floor = integer(value);
    need(floor <= INT_MAX, "invalid milestone");
  }
  STRS(kind, "coverage-unit", "boundary", "experiment", "hypothesis", "claim") {
    for (int i = 0; i < a.count; i++) {
      atlas_row *r = a.row + i;
      if (!eq(r->kind, kind))
        continue;
      bool match = since ? atlas_after(r->id, floor) : atlas_gap(r);
      if (since && eq(kind, "hypothesis"))
        EACH(id, r->refs) if (atlas_after(text(id), floor)) match = true;
      if (match)
        add(selected, S_(fmt("%s=%s", r->id, r->status)));
    }
  }
  if (since)
    printf("WORLDLINE_ATLAS_CHANGED=PASS\nsince=%lld\nchanged=%d\n", floor, len(selected));
  else
    printf("WORLDLINE_ATLAS_GAPS=PASS\ngaps=%d\n", len(selected));
  EACH(line, selected) puts(text(line));
}
static void atlas_sensitivity(T dir, bool gaps) {
  J rows = lines(path(dir, gaps ? "sensitivity-gaps.tsv" : "sensitivity.tsv"));
  T header = gaps ? "priority\tmutant\tdetected\tsurvived\tnot-exercised\tinconclusive\tnext_observation"
                  : "game\tdomain\tmutant\tcase\tstatus\tline\ttick\tobservation";
  need(eq(strAt(rows, 0), header), "unknown sensitivity format");
  J allowed = words("detected survived not-exercised inconclusive");
  for (int i = 1; i < len(rows); i++) {
    J cols = split(strAt(rows, i), "\t");
    need(len(cols) == (gaps ? 7 : 8), "invalid sensitivity row");
    if (!gaps)
      need(has(allowed, strAt(cols, 4)), "unexpected sensitivity outcome");
    else
      for (int k = 2; k <= 5; k++) {
        T n = strAt(cols, k);
        need(*n && !n[strspn(n, "0123456789")], "invalid sensitivity count");
      }
  }
  EACH(row, rows) puts(text(row));
}
