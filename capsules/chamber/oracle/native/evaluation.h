/* The rubric and exercise belong to Capsule C. This adapter never promotes a proposal. */
static J skill(void) {
  J pages = D();
  T roots[] = {cap, root};
  for (int i = 0; i < 2; i++) {
    T dir = path(roots[i], "skills");
    if (!directory(dir))
      continue;
    EACH(v, children(dir)) {
      T file = path(path(dir, text(v)), "SKILL.md");
      if (regular(file)) {
        char *dest = alloc(PATH_MAX);
        need(realpath(file, dest), file);
        set(pages, text(v), S_(dest));
      }
    }
  }
  if (!len(args)) {
    result = size(pages) >= 7 ? 0 : 2;
    return pages;
  }
  T name = strAt(args, 0);
  puts(readfile(s(pages, name)));
  return NULL;
}
static J proposal(void) {
  J r = regression();
  if (result || !truth(get(r, "reduced_trigger_confirmed"))) {
    if (!result)
      result = 2;
    return r;
  }
  J change = O("status", S_("review required"), "skill", S_("echo-chamber"), "base",
               S_(filehash(path(cap, "skills/echo-chamber/SKILL.md"))), "evidence",
               S_(filehash(path(here, "chest.evidence.json"))), "example", r, "suggestion",
               S_("Cross actor contention with both sides of a spatial boundary. Check each cursor at claim "
                  "and after return."),
               "require",
               L(S_("review by a person"), S_("no lost checks"), S_("improvement on fresh withheld tasks")));
  publish(strAt(args, 0), change);
  return change;
}
static J passed_checks(J record, J deck) {
  need(size(record) == len(deck), "one entry per task required");
  J out = A();
  EACH(v, deck) {
    T key = s(v, "id");
    J items = array(field(record, key));
    need(len(items) == len(get(v, "criteria")), "expected one boolean per check");
    EACH(x, items) {
      need(json_is_boolean(x), "expected boolean");
      if (truth(x))
        add(out, S_(fmt("%s/%zu", key, xi + 1)));
    }
  }
  return sorted(out);
}
static J score(T source, J passes) {
  char src[PATH_MAX];
  need(realpath(source, src), source);
  J checks = D();
  STRS(cc, "clang", "gcc") {
    T exe = scratch(cc), output = scratch("report");
    J cmd = words(fmt("timeout 20 %s -std=c11 -O2 -Wall -Wextra -Wconversion -Werror -fsanitize=undefined "
                      "-fno-sanitize-recover=all",
                      cc));
    add(cmd, S_(src));
    add(cmd, S_(path(cap, "tests/beautiful/grade.c")));
    add(cmd, S_("-o"));
    add(cmd, S_(exe));
    bool ok = !run(cmd, tmp, NULL, "/dev/null", NULL) &&
              !run(L(S_("timeout"), S_("4"), S_(exe)), tmp, NULL, output, NULL) &&
              eq(trim(readfile(output)), "69632");
    if (ok)
      add(passes, S_(cc));
    set(checks, cc, S_(ok ? pass : fail));
  }
  return O("source", S_(filehash(src)), "checks", checks);
}
static J evaluation(bool grade) {
  T a = strAt(args, 0), b = strAt(args, 1);
  J x = A(), y = A(), out;
  if (grade) {
    T file = path(cap, "evals/decision-cases.json");
    J deck = array(load(file));
    x = passed_checks(load(a), deck);
    y = passed_checks(load(b), deck);
    out = O("rubric", S_(filehash(file)), "lost", minus(x, y), "gained", minus(y, x));
    result = subset(x, y) ? 0 : 1;
  } else {
    J control = score(a, x), candidate = score(b, y);
    out = O("control", control, "candidate", candidate, "task", S_(filehash(path(cap, "evals/transfer.md"))),
            "grader", S_(filehash(path(cap, "tests/beautiful/grade.c"))), "skill",
            S_(filehash(path(cap, "skills/c-best-practices/SKILL.md"))));
    result = len(y) == 2 ? 0 : 1;
  }
  set(out, "outcome", S_(!subset(x, y) ? "regression" : !subset(y, x) ? "improved" : "tie"));
  set(out, "adoption", S_(grade ? "new withheld trial and human review required" : "review required"));
  if (!grade)
    set(out, "scope", S_("one paired task, two compilers"));
  return out;
}
static J cycle(void) {
  T base = path(cap, "examples/storage"), source = readfile(path(base, "capsules/transfer/transfer.c")),
    loop = strstr(source, "  while (");
  need(loop, "reference loop changed");
  T directory_ = make_room("proposal");
  need(!mkdir(path(directory_, "reserved"), 0700), "cannot reserve controls");
  const T variants_[][2] = {
      {"candidate", "if (request > allowance(held)) return (stacks){stock, held};"},
      {"reserved/unlimited",
       "if (held < 64 && request > 64 - held && stock > 64 - held) return (stacks){stock - 1, held + 1};"},
      {"reserved/overfull",
       "if (held < 64 && stock > 64 - held && request > 64 - held) return (stacks){stock - 1, 65};"},
      {"reserved/one-short",
       "if (held && held < 64 && stock >= 64 - held && request >= 64 - held) request = 63 - held;"},
      {"reserved/skip-last", "if (held == 63) request = 0;"},
      {"reserved/no-partial", "if (request > stock) request = 0;"},
      {"reserved/double", "if (request < 32) request *= 2;"},
      {"reserved/zero", "if (!request) request = 1;"},
      {"reserved/only-empty", "if (held != 0) request = 0;"},
      {"reserved/limit", "if (stock == 64 && request == 64) request = 32;"},
      {"reserved/transpose", "unsigned t = request; request = stock; stock = t;"},
      {"reserved/round", "request &= ~1u;"},
      {"reserved/single", "if (stock == 1) request = 0;"},
  };
  for (size_t i = 0; i < sizeof variants_ / sizeof variants_[0]; i++)
    put_text(fmt("%s/%s.c", directory_, variants_[i][0]),
             fmt("%s  %s\n%s", slice(source, loop - source), variants_[i][1], loop));
  T script_ = path(base, "cycle.sh"), step_ = "python3 \"$base/variants.py\" \"$root/proposal\"";
  J body = lines(script_);
  int matched = 0;
  EACH(line, body) if (eq(text(line), step_)) {
    json_array_set(body, linei, S_("cp -R \"$1\" \"$root/proposal\""));
    matched++;
  }
  need(matched == 1, "storage proposal step changed, review the adapter");
  result =
      run(L(S_("bash"), S_("-c"), S_(join(body, "\n")), S_(script_), S_(directory_)), NULL, NULL, NULL, NULL);
  return NULL;
}
