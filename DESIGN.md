# Worldline 3

Worldline 3 is the working interface for Beta 1.7.3 experiments. Worldline 2
continues to supply the reference drivers and historical evidence. Reuse a domain
until its replacement agrees on every applicable case, including failures and
unresolved cases. Keep version 2 available throughout the transition.

## Who answers a question

1. The Echo Chamber chooses inputs and actions, including boundary conditions,
   player ordering, restarts and interactions. A Moment identifies the setup,
   actions, observations, assumptions and checks.
2. A Java driver asks a locally supplied official JAR. A reviewed recording can
   answer an identical question within the same scope. Store the runtime, driver,
   seed policy, configuration and projection with the result.
3. Run the candidate separately. Hold the input fixed. Compare the first differing
   tick and field where a full trace is available. Preserve disagreements locally.
4. Require a pass on every applicable criterion. An unstable reference, absent
   observation or missing target stays unresolved. The Lab may propose a faster
   candidate. It cannot change its own criteria, budget or evidence.

The normal product is the official game with Lazuli Loader. Use the following
comparisons as a development plan. They do not constitute a completed test matrix.

| Question | Control | Candidate |
| --- | --- | --- |
| What did the loader change? | Original game | Same game with loader only |
| What did the optimization change? | Loader only | Loader plus one optimization |
| What does the pack change? | Loader plus pack | Same pack plus that optimization |
| Does hosting change a mod? | Singleplayer with that pack | Gold with the same pack |

Gold hosts a client world. A dedicated vanilla server follows its own rules.
Check them against their respective controls. Keep fidelity, performance and
intentional policy changes separately reviewable. Compare identical observable
behavior before timing an optimization. Measure tick or frame distributions,
peak memory, allocation, warmup and the cost of native transfers under fixed load.

## Language boundaries

| Owner | Responsibility |
| --- | --- |
| Worldline C | Native commands, batching, trace comparison, validation, storage, scheduling and game-specific criteria |
| Capsule C | Generic checks, mutation, calibration, the optimization Lab and reusable experiments |
| JVM | The game, loader hooks, observation and proof drivers |

The [native CLI](capsules/chamber/oracle/native/main.c) owns planning, archive
inspection, graphs, criteria, calibration and proof orchestration. Its differential
test compares 45 invocations against the frozen Java CLI at 2dd0048, including
failed and unresolved cases. Only executable identities and the checkout path
of the local skill differ by design. The [development SDK](docs/sdk.md) keeps
the public Playtest runner as a versioned provider. Bash bootstraps
the tools. The server probes keep the Java 8 game process separate from Java 21 tooling.
The [paired client](docs/baseline.md) uses Java 21 for both launches to satisfy the loader.

The simulator is retired. Its earlier implementation remains in private history.
The [replay library](docs/replay.md) preserves its independently observed
questions and answer digests. A test fixture such as a slot transfer can model a
specific proposed behavior. Only observed game evidence can establish fidelity.

### Asking the original game

`ask` runs one process of the game per situation, in the order given, so whoever calls it decides what comes first. It uses the
CPUs it is lent and runs behind everything else. What a game says stays in memory. Only the hash of its trace is kept, in a file named by who
answered and what was asked, because traces have 1.5 to 39 MB and hashes are enough to tell that two sides agree. To see
where they part, that one situation is played again.

In one historical run, all 118 frozen server cases were asked this way and gave the frozen hash, in 9.5 minutes on 10 threads. The first attempt used Java 21 and
got 40 of them wrong and 4 unanswered, so the Java that sealed the evidence is part of who answers.

Still missing: asking a kept situation again as part of the random sample, to notice an original that does not repeat itself.
Version 2 plays each case four times for that reason.

For two mods, run the baseline, each mod alone and both together.

## Everything is a capsule

A capsule is a folder with a contract (`capsule.h`), an implementation and a judge. The implementation can be thrown
away and written again. The contract, the judge and the answers stay. A program is a capsule too, judged from outside.

| Capsule | Owns |
| --- | --- |
| `base` | borrowed text, arenas, how the program refuses |
| `file` | reading a file without copying it |
| `sha256` | the hash, with CPU instructions and without |
| `whole` | whether a trace is complete |
| `sealed` | whether a trace is the frozen one of its script |
| `diff` | the first tick and field where two traces part |
| `wl` | commands and reports |
| `suite` | external Java projects' [versioned projections](docs/sdk.md) and reproducibility checks |
| `ask` | putting situations to the original game and keeping the answers |
| `replay` | framed batches, reversed execution order and reference answer checks |
| `latency` | repeated timing range decisions for the [profiler](docs/profiler.md) |
| `questions` | deterministic situation generation, seeded sampling and question extraction |
| `paired` | repeated original and loader launches, trace agreement and process measurements |
| `chamber` | material balance at a settled observation and the experiment adapters |
| `slots` | full stack identity for a chest, player and cursor under left and right clicks |

What a capsule depends on is read from its includes. There is no list to keep up to date.

## What keeps this repository clean

Consumer code, inputs and acceptance criteria belong to the consumer. The
[kit check](capsules/suite/oracle/self.sh) exercises a synthetic project with
the exported tools in a clean environment. Offline checks clear live evidence
paths. Only explicit integration experiments may require external products.
Keep the probe API out of shipping JARs and the verifier free of consumer imports.

Versions 1 and 2 grew by adding. Version 2 reached 407,000 lines of Java, and its limits on file length were met by
cutting classes into parts. So no rule here is a number of lines. Each one answers to something measured there.
`./capc repo .` checks them all, and the commit hook refuses what it refuses.

| What happened in version 2 | Rule |
| --- | --- |
| 1,312 files and 133,793 lines in one oracle folder: each scenario was a program | `known-files`: every file has a role, and a situation can only be data |
| 13% of the code in blocks repeated in other files | `no-copies`: two functions that differ only in names are one |
| Classes nobody used | `used`: every exported function has a user besides its judge |
| Names such as `m423`, `tail`, `Part2` | `names`: a name says what the thing does |
| Classes cut in pieces to fit a limit | `shape`: every decision must change an answer or save time |
| Anything could reach anything | `one-direction`, `private` |
| Errors swallowed | `system.tsv`: every system function a capsule calls is listed with its reason |
| Pages that described what was gone | `pages`: a page points only to what exists |
| Rules changed together with the code they judged | `rules-apart`: separate commits, and a line that says why |

A capsule's own limits are its records: time, stack and the planted defects its judge does not notice. They were
measured, not chosen, and `capc record` only accepts better ones.

**What the rules do not see:** copied blocks inside different functions, a bad idea that is well judged, and a judge
that is wrong in the same way as the code.

## What version 2 taught us about speed

Case `m1-world` on the official server JAR, one run of 7 seconds on a Ryzen 7 7700, sampling Java code only:

| Where the time goes | Share of samples |
| --- | --- |
| Preparing the terrain before the first tick | 51% |
| Worldline comparison, summaries and text | 41% |
| The game's ticks | 6% |


These samples describe one run. Re-profile today's loader and game on both sides
before choosing an optimization. The results cannot predict a native speedup.

## Transition checklist

- [x] Keep the approved version 2 archive readable through `./wl archive`.
- [x] Replay reviewed world, terrain and historical questions without a C game model.
- [x] Separate loader receipts from available, comparable script inputs.
- [ ] Rerun client controls on a common JDK and bind the results to reviewed inputs.
- [ ] Verify the loader-only baseline, then benchmark a single independently switchable optimization.
- [x] Migrate bridge infrastructure under differential tests. Keep the JVM drivers.
- [ ] Retire each version 2 dependency only after corresponding verdicts match.
- [ ] Review source provenance, historical artifacts and licensing before any public release.
