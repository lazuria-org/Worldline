// clang-format off
#include "runtime.h"
#include "moments.h"
#include "inventory.h"
#include "archive.h"
#include "replay.h"
#include "handoffs.h"
#include "composition.h"
#include "world.h"
#include "atlas.h"
#include "atlas_live.h"
#include "atlas_query.h"
#include "contracts.h"
#include "graph.h"
#include "routes.h"
#include "live.h"
#include "mods.h"
#include "wire.h"
#include "evaluation.h"
#include "research.h"
#include "sensitivity.h"
#include "stalls.h"
#include "peer.h"
#include "expedition.h"
#include "checks.h"
#include "pilot.h"
// clang-format on
static const struct {
  T cmd, usage;
} commands[] = {
    {"doctor", "--live"},
    {"skills", "[NAME]"},
    {"archive", ""},
    {"evidence", "[GAME/VARIANT/DOMAIN]"},
    {"census", ""},
    {"sensitivity", "[MUTANT [CASE]]"},
    {"proof", "server|client|seams|lighting|terrain|census|saves|render|realtime|wire|protocol "
              "[CASE|verify|preflight] [--game ID]"},
    {"inventory", "--mods A B"},
    {"coverage", "--full FILE"},
    {"session", "--live"},
    {"peer", "DIRECTORY --out FILE"},
    {"expedition", "DIRECTORY --out FILE"},
    {"stalls", "TRACE --repeat TRACE --limit-ms N --out FILE"},
    {"catalog", ""},
    {"persistence", ""},
    {"simulate", "--out FILE --full FILE"},
    {"propose", "FILE"},
    {"discover", "FOLDER --contracts FILE"},
    {"assess", "PROFILE OBSERVATIONS --machine ID"},
    {"routes", "MANIFEST|mango --live --all --template --observations FILE --reference FILE --matrix DIR --out FILE"},
    {"mods", "--live --calibrate --jobs N --pair A B --pin FILE"},
    {"plan", "--all --sample N --seed N --mods A B --script INDEX"},
    {"echo", "--all --sample N --seed N --jobs N --live --plant --candidate FILE --out FILE"},
    {"check", "--live --jobs N"},
    {"gate", "--live --jobs N --release"},
    {"compose", "--auto [CAPSULE ...] --graph NAME_OR_PATH --moments --plan --suggest --template "
                "--scripts FOLDER --observations FILE --all --case INDEX --plant "
                "order|stale|loss --calibrate --live --jobs N --out FILE"},
    {"situations", "world COUNT SEED FOLDER"},
    {"unpack", "CASES FOLDER"},
    {"cycle", ""},
    {"eval", "CONTROL.c CANDIDATE.c"},
    {"grade", "CONTROL.json CANDIDATE.json"},
    {NULL, NULL}};

static void one(T names) {
  int found = 0;
  EACH(k, words(names)) if (flag(text(k))) found++;
  need(found <= 1, fmt("choose one of %s", join(words(names), ", ")));
}
static void parse_options(int argc, char **argv) {
  args = A();
  flags = D();
  T usage = NULL;
  for (int i = 0; commands[i].cmd; i++)
    if (eq(command, commands[i].cmd))
      usage = commands[i].usage;
  need(usage, "unknown command");
  J allowed = words(usage);
  for (int i = 2; i < argc;) {
    T a = argv[i++];
    if (!prefix(a, "--")) {
      add(args, S_(a));
      continue;
    }
    T p = strchr(a, '='), word = p ? slice(a, p - a) : a, k = word + 2;
    need(has(allowed, word) && !flag(k), fmt("unknown or repeated option %s", a));
    int n = has(words("all live release plan template suggest calibrate moments"), k) ||
                    (eq(k, "plant") && eq(command, "echo"))
                ? 0
            : eq(k, "mods") || eq(k, "pair") ? 2
            : eq(k, "auto")                  ? -1
                                             : 1;
    J values = A();
    if (p) {
      need(n, "unexpected value");
      add(values, S_(p + 1));
    }
    while (i < argc && !prefix(argv[i], "--") && (n < 0 || len(values) < n))
      add(values, S_(argv[i++]));
    need(n < 0 || len(values) == n, fmt("missing value for %s", a));
    set(flags, k, values);
  }
  int n = eq(command, "skills")                             ? (len(args) > 0)
          : has(words("propose discover routes stalls peer expedition"), command)  ? 1
          : has(words("eval grade assess unpack"), command) ? 2
                                                            : 0;
  need(len(args) == n, fmt("usage: ./wl %s %s", command, usage));
  if (eq(command, "compose")) {
    one("graph auto");
    one("plan suggest template");
    one("case all");
    one("plant calibrate");
    need(!flag("scripts") || (flag("moments") && flag("plan")), "--scripts requires --moments --plan");
  }
  if (eq(command, "routes"))
    one("template observations live matrix");
  if (eq(command, "echo"))
    one("live plant candidate");
  need(count("jobs", 4) >= 1 && count("jobs", 4) <= 8, "choose 1 to 8 parallel JVMs");
}
static J dispatch(void) {
  if (eq(command, "stalls"))
    return stalls();
  if (eq(command, "peer"))
    return peer_transfer();
  if (eq(command, "expedition"))
    return expedition();
  if (eq(command, "skills"))
    return skill();
  if (eq(command, "cycle"))
    return cycle();
  if (eq(command, "propose"))
    return proposal();
  if (eq(command, "eval") || eq(command, "grade"))
    return evaluation(eq(command, "grade"));
  if (eq(command, "check") || eq(command, "gate"))
    return pilot();
  if (eq(command, "routes"))
    return routes_command();
  if (eq(command, "mods"))
    return mods_command();
  if (eq(command, "archive"))
    return archive();
  if (eq(command, "inventory"))
    return inventory_index();
  if (eq(command, "simulate")) {
    J full = optional("full"), candidate = worker(O("rows", select_rows(full != NULL, 0, 0)));
    if (flag("out"))
      publish(opt("out", NULL), candidate);
    return evaluate(candidate, full);
  }
  if (eq(command, "compose")) {
    if (flag("moments"))
      return world();
    if (flag("graph") || flag("auto") || flag("suggest") || flag("template") || flag("observations") ||
        flag("plan"))
      return graph_command();
    J rows = select_rows(flag("all") || flag("case"), 0, 0);
    if (flag("case"))
      rows = L(item(rows, count("case", 0)));
    return composition(rows, opt("plant", ""), flag("calibrate"), flag("live"));
  }
  if (eq(command, "session"))
    return session_command(flag("live"));
  if (eq(command, "persistence"))
    return persistence();
  if (eq(command, "coverage"))
    return coverage(optional("full"));
  if (eq(command, "echo"))
    return echo_command();
  if (eq(command, "doctor"))
    return doctor();
  if (eq(command, "catalog"))
    return catalog;
  if (eq(command, "plan")) {
    if (flag("script")) {
      need(!flag("mods"), "choose a single vanilla script");
      fputs(script(item(selection(), count("script", 0))), stdout);
      return NULL;
    }
    return plan();
  }
  if (eq(command, "discover"))
    return discover();
  if (eq(command, "assess"))
    return assessment();
  stop("unknown command");
}
int main(int argc, char **argv) {
  if (argc < 2 || eq(argv[1], "--help") || eq(argv[1], "-h")) {
    puts("Worldline b1.7.3 development and evidence. See docs/toolchain.md.");
    for (int j = 0; commands[j].cmd; j++)
      printf("  ./wl %s %s\n", commands[j].cmd, commands[j].usage);
    puts("  ./wl runtime --help\n  ./wl jvm COMMAND [ARGS]\n  ./wl atlas --help\n  ./wl baseline "
         "client|server --live NEW_FOLDER [JOBS [CASE]]\n  ./wl chambers CAPSULE NEW_FOLDER "
         "JOBS SECONDS\n  ./wl sdk | playtest | profile | diff | verify | ask | replay | lab | queue | "
         "raw-echo");
    return 0;
  }
  for (int i = 2; i < argc; i++)
    if (eq(argv[i], "--help") || eq(argv[i], "-h"))
      for (int j = 0; commands[j].cmd; j++)
        if (eq(commands[j].cmd, argv[1])) {
          printf("./wl %s %s\n", commands[j].cmd, commands[j].usage);
          return 0;
        }
  mem = arena_new((size_t)2 << 30);
  json_set_alloc_funcs(alloc, keep);
  root = env("WL_ROOT");
  here = path(root, "capsules/chamber/oracle");
  cap = env("CAPSULE_C");
  tmp = env("WL_TMP");
  command = argv[1];
  if (eq(command, "sensitivity") && argc > 2)
    return run_sensitivity(argc, argv);
  if (eq(command, "proof"))
    return run_proof(argc, argv);
  if (eq(command, "census") || eq(command, "evidence") || eq(command, "sensitivity")) {
    J report = NULL;
    if (eq(command, "evidence")) {
      need(argc == 2 || argc == 3, "see ./wl evidence --help");
      J records = evidence_records();
      report = argc == 3
                   ? field(records, argv[2])
                   : O("scope", S_("historical receipts"), "count", N(size(records)), "records", records);
    } else {
      need(argc == 2, "unexpected arguments");
      report = eq(command, "census") ? research_census() : sweep_summary();
    }
    puts(dump(report, JSON_INDENT(2)));
    return 0;
  }
  if (eq(command, "atlas")) {
    int rc = atlas_command(argc, argv);
    need(!fflush(stdout) && !ferror(stdout), "output failed");
    return rc;
  }
  chest = data("chest.json");
  axes = field(chest, "axes");
  profiles = data("profiles.json");
  catalog = data("catalog.json");
  if (eq(command, "_worker") && argc == 3) {
    puts(dump(work_inputs(load(argv[2])), JSON_COMPACT));
    return fflush(stdout) ? 2 : 0;
  }
  parse_options(argc, argv);
  J output = dispatch();
  if (output) {
    if (flag("out") && (eq(command, "compose") || eq(command, "stalls") || eq(command, "peer") || eq(command, "expedition") || (eq(command, "routes") && !flag("live"))))
      publish(opt("out", NULL), output);
    puts(dump(output, JSON_INDENT(2)));
  }
  need(!fflush(stdout) && !ferror(stdout), "output failed");
  return result;
}
