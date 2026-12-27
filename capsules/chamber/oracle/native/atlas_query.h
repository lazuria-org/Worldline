/* Worldline 2's search order is part of the agent interface. Resolve ties by ID
 * and expand each frontier in order, using references in both directions. */
typedef struct {
  atlas_row *row;
  int score, depth;
} atlas_hit;
static int atlas_rank(const void *left, const void *right) {
  const atlas_hit *a = left, *b = right;
  return a->score != b->score ? b->score - a->score : strcmp(a->row->id, b->row->id);
}
static void atlas_search(atlas a, T term) {
  need(!blank(term), "empty Atlas query");
  J found = A();
  for (int i = 0; i < a.count; i++) {
    atlas_row *r = a.row + i;
    T haystack = fmt("%s\n%s\n%s\n%s", r->id, r->subject, join(r->evidence, "\n"), join(r->refs, "\n"));
    if (strcasestr(haystack, term))
      add(found, S_(r->id));
  }
  printf("WORLDLINE_ATLAS_SEARCH=PASS\nmatches=%d\n", len(found));
  EACH(id, found) puts(text(id));
}
static J atlas_terms(T phrase) {
  char *p = fmt("%s", phrase);
  for (char *c = p; *c; c++)
    if (!isalnum((unsigned char)*c))
      *c = ' ';
  J terms = D();
  EACH(v, words(p)) {
    T term = text(v);
    size_t n = strlen(term);
    set(terms, term, B(1));
    if (n > 3 && suffix(term, "ies"))
      set(terms, fmt("%sy", slice(term, n - 3)), B(1));
    else if (n > 3 && suffix(term, "s"))
      set(terms, slice(term, n - 1), B(1));
    T extra = "";
    if (eq(term, "chunk") || eq(term, "chunks"))
      extra = "region terrain worldgen save";
    if (eq(term, "light") || eq(term, "lighting"))
      extra = "skylight opacity emission";
    if (eq(term, "tick") || eq(term, "ticks"))
      extra = "scheduler random-tick clock";
    if (eq(term, "block") || eq(term, "blocks"))
      extra = "state placement break";
    if (eq(term, "save") || eq(term, "persistence"))
      extra = "reload region chunk";
    if (eq(term, "mob") || eq(term, "ai") || eq(term, "pathfinding"))
      extra = "entity route path hostile target";
    EACH(k, words(extra)) set(terms, text(k), B(1));
  }
  return keys(terms);
}
static int atlas_score(atlas_row *r, T phrase, J terms) {
  T facet = prefix(phrase, "tag:") ? phrase + 4 : phrase;
  bool tagged = has(r->tags, facet);
  if (!tagged)
    STRS(prefix_, "domain-", "subsystem-", "category-", "status-", "certainty-", "artifact-", "layer-",
         "surface-")
  if (prefix(facet, prefix_) && facet[strlen(prefix_)])
    return 0;
  T tags = join(r->tags, "\n"), refs = join(r->refs, "\n"), evidence = join(r->evidence, "\n");
  int score = tagged ? 160 : 0;
  if (!strcasecmp(r->id, phrase) || eq(r->token, phrase))
    score += 200;
  if (strcasestr(r->id, phrase))
    score += 90;
  if (strcasestr(r->subject, phrase))
    score += 75;
  EACH(k, terms) {
    T v = text(k);
    if (strcasestr(r->id, v))
      score += 28;
    if (strcasestr(r->subject, v))
      score += 22;
    if (strcasestr(tags, v))
      score += 18;
    if (strcasestr(refs, v))
      score += 10;
    if (strcasestr(evidence, v))
      score += 6;
  }
  return score + (score && eq(r->status, "VERIFIED") ? 5 : 0);
}
static int atlas_select(atlas a, T query, int budget, int depth, atlas_hit *hits) {
  need(!blank(query) && strlen(query) <= 4096, "expected 1..4096 query bytes");
  need(budget >= 1 && budget <= 1000 && depth >= 0 && depth <= 3, "invalid Atlas budget or depth");
  atlas_taxonomy(a);
  T phrase = atlas_fold(trim(query), 0, 0);
  J terms = atlas_terms(phrase);
  int n = 0;
  for (int i = 0; i < a.count; i++) {
    int score = atlas_score(a.row + i, phrase, terms);
    if (score)
      hits[n++] = (atlas_hit){a.row + i, score, 0};
  }
  qsort(hits, n, sizeof(*hits), atlas_rank);
  int direct = depth && budget > 1 ? budget / 2 : budget;
  if (direct > 100)
    direct = 100;
  if (n > direct)
    n = direct;
  J seen = D();
  for (int i = 0; i < n; i++)
    set(seen, hits[i].row->id, B(1));
  int start = 0;
  for (int level = 1; level <= depth && n < budget; level++) {
    int end = n;
    for (int i = start; i < end && n < budget; i++) {
      atlas_row *r = hits[i].row;
      J adjacent = clone(r->refs);
      need(!json_array_extend(adjacent, r->incoming), "invalid Atlas graph");
      EACH(id, sorted(adjacent)) {
        if (n >= budget)
          break;
        if (get(seen, text(id)))
          continue;
        set(seen, text(id), B(1));
        int score = hits[i].score - 25 * level;
        hits[n++] = (atlas_hit){lookup_atlas(a, text(id)), score > 0 ? score : 1, level};
      }
    }
    start = end;
  }
  return n;
}
static void atlas_query(atlas a, T query, bool index_, int budget, int depth, bool json) {
  atlas_hit *hits = alloc(a.count * sizeof(*hits));
  int n = atlas_select(a, query, budget, depth, hits);
  if (index_)
    printf("WORLDLINE_ATLAS_INDEX=PASS\nmatches=%d\n", n);
  else {
    puts("WORLDLINE_ATLAS_CONTEXT=PASS");
    if (!json)
      printf("query=%s\nrecords=%d\n", query, n);
  }
  J rows = A();
  for (int i = 0; i < n; i++) {
    atlas_row *r = hits[i].row;
    T relation = hits[i].depth ? fmt("GRAPH_DEPTH_%d", hits[i].depth) : "MATCH";
    if (index_)
      printf("score=%d\t%s\t%s\t%s\t%s\t%s\n", hits[i].score, r->id, r->status, r->certainty,
             join(r->tags, ","), r->subject);
    else if (json) {
      add(rows,
          O("id", S_(r->id), "kind", S_(r->kind), "status", S_(r->status), "certainty", S_(r->certainty),
            "relation", S_(relation), "score", N(hits[i].score), "subject", S_(r->subject), "domains",
            r->domains, "subsystems", r->systems, "tags", r->tags, "evidence", r->evidence, "refs", r->refs));
    } else {
      printf("\n[%s]\nkind=%s\nstatus=%s\ncertainty=%s\nrelation=%s\nsubject=%s\ndomains=%s\nsubsystems=%"
             "s\ntags=%s\n",
             r->id, r->kind, r->status, r->certainty, relation, r->subject, join(r->domains, ","),
             join(r->systems, ","), join(r->tags, ","));
      atlas_sources(r);
    }
  }
  if (json)
    puts(dump(O("schema", S_("WORLDLINE-ATLAS-CONTEXT/1"), "query", S_(query), "records", rows),
              JSON_COMPACT));
}
static int atlas_command(int argc, char **argv) {
  T op = argc >= 3 ? argv[2] : "", arg = argc >= 4 ? argv[3] : NULL;
  if (eq(op, "--help") || eq(op, "-h")) {
    puts("./wl atlas status|coverage|gaps|taxonomy|tags|export\n"
         "./wl atlas show|evidence|graph ID\n./wl atlas search|index QUERY\n"
         "./wl atlas context QUERY [--json] [--budget=N] [--depth=N]\n"
         "./wl atlas changed --since MILESTONE\n./wl atlas sensitivity DIRECTORY [--gaps]");
    puts("./wl atlas extensions PROJECT\n./wl atlas SEED RADIUS NEW.html [--full]");
    return 0;
  }
  if ((argc == 5 || argc == 6) && (*op == '-' || isdigit((unsigned char)*op))) {
    need(argc == 5 || eq(argv[5], "--full"), "expected --full");
    atlas_seed(integer(op), integer(arg), argv[4], argc == 6);
    return 0;
  }
  if (eq(op, "sensitivity")) {
    need(argc == 4 || (argc == 5 && eq(argv[4], "--gaps")),
         "expected sensitivity directory and optional --gaps");
    atlas_sensitivity(arg, argc == 5);
    return 0;
  }
  atlas a = atlas_load();
  if (argc == 4 && eq(op, "extensions")) {
    atlas_extensions(a, arg);
    return 0;
  }
  if (argc == 3 && (eq(op, "status") || eq(op, "taxonomy") || eq(op, "tags")))
    atlas_summary(a, op);
  else if (argc == 3 && eq(op, "export"))
    printf("WORLDLINE_ATLAS_EXPORT=PASS\nsha256=%s\n%s", ATLAS_DIGEST, a.bytes);
  else if (argc == 3 && eq(op, "coverage"))
    atlas_coverage(a);
  else if (argc == 3 && eq(op, "gaps"))
    atlas_list(a, NULL);
  else if (argc == 5 && eq(op, "changed") && eq(arg, "--since"))
    atlas_list(a, argv[4]);
  else if (argc == 4 && eq(op, "search"))
    atlas_search(a, arg);
  else if (argc == 4 && eq(op, "index"))
    atlas_query(a, arg, true, 50, 0, false);
  else if (argc >= 4 && eq(op, "context")) {
    I depth = 1, budget = 64;
    bool json = false;
    for (int i = 4; i < argc; i++) {
      T k = argv[i];
      if (eq(k, "--json") || eq(k, "--format=json"))
        json = true;
      else if (prefix(k, "--budget="))
        budget = integer(k + 9);
      else if (prefix(k, "--depth="))
        depth = integer(k + 8);
      else
        stop("unknown Atlas context option");
    }
    need(depth >= 0 && depth <= 3 && budget >= 1 && budget <= 1000, "invalid Atlas budget or depth");
    atlas_query(a, arg, false, (int)budget, (int)depth, json);
  } else if (argc == 4 && (eq(op, "show") || eq(op, "evidence") || eq(op, "graph"))) {
    atlas_row *r = lookup_atlas(a, arg);
    if (eq(op, "show"))
      printf("WORLDLINE_ATLAS_SHOW=PASS\n%s", r->raw);
    else if (eq(op, "evidence")) {
      printf("WORLDLINE_ATLAS_EVIDENCE=PASS\nid=%s\nstatus=%s\n", r->id, r->status);
      atlas_sources(r);
    } else {
      J edges = atlas_edges(r);
      printf("WORLDLINE_ATLAS_GRAPH=PASS\nid=%s\nedges=%d\n", arg, len(edges));
      EACH(e, edges) puts(text(e));
    }
  } else
    stop("invalid Atlas command, use ./wl atlas --help");
  return 0;
}
