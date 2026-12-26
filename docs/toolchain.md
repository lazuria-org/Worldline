# Worldline b1.7.3 developer guide

Use `./wl` from this checkout on Linux x64 or WSL. The launcher resolves the neighboring
Capsule C checkout or `CAPSULE_C`. Changes to game evidence and game-specific decisions live
here. The generic judges, skills and Lab have one owner in Capsule C. There is no installed
service. Use JDK 21, Bash, Git, Clang, GCC and executable temporary storage under `/dev/shm`.
C checks material balance, stack transfers and slot clicks. Java 21 plans experiments and
evaluates observations. The pinned game runs in separate Java 8 processes selected by `GAME_JDK`.

The launcher looks for the tooling JDK in `JAVA_HOME`, on `PATH`, then under
`~/.local/share/jdk/21`. No package manager or daemon is required. A private directory
under `/dev/shm` holds classes shared across worktrees. A lock protects the initial
compilation. Saving a C source does not recompile Java. Native commands such as
`fast`, `build` and `watch` start Capsule C directly.

The Java sources in `capsules/chamber/oracle/tool` are the workbench and its tests.
`./wl check` runs the checks without a test framework. Reproduce generated questions
with `./wl situations capsules/flower 200 1 FOLDER`. Use a fresh folder. Extract the
questions from a stored batch with `./wl unpack capsules/flower/cases.bin FOLDER`.
The SHA-256 reference records the JDK provider and runtime version in the first frame.
After changing the JDK, audit the stored answers and review any new identity separately.

## One working loop

| Task | Command |
| --- | --- |
| Check paths and versions of the game reference | `./wl doctor` or `./wl doctor --live` |
| Find the seven skill files and read one | `./wl skills` and `./wl skills worldline-c-idiomatic` |
| Work on a capsule | `./wl fast capsules/chamber` or `./wl watch capsules/diff` |
| Check the vanilla archive against reviewed Java 8 receipts | `./wl archive` |
| Inspect the criteria, Moment and selected cases | `./wl catalog` and `./wl plan` |
| Inspect a lockstep input | `./wl plan --script 0` |
| Test the pilot, storage judge and conflict calibration | `./wl check` |
| Run the composed chest experiment or its three negative controls | `./wl compose --all` and `./wl compose --calibrate` |
| Look for new interactions in production C | `./wl compose --suggest` or `./wl compose --auto climate ground caves land terrain --suggest` |
| Generate world Moments from the discovered graph | `./wl compose --moments --plan` or `./wl compose --moments --auto day snow --live` |
| Discover interactions or prepare observations | `./wl compose --graph world --plan` and `./wl compose --graph world --template` |
| Audit all scoped chest obligations | `./wl coverage` |
| Check the official wire session | `./wl session` or `./wl session --live` |
| See the intentional recipe conflict or test the detector | `./wl mods` or `./wl mods --calibrate` |
| Judge the repository and require complete evidence for release | `./wl gate` and `./wl gate --release` |
| Compare traces or verify an evidence directory | `./wl diff EXPECTED ACTUAL` and `./wl verify EVIDENCE TRACES` |
| Queue official server situations in order | `./wl ask KEPT SITUATION...` |
| Audit raw comparator answers using Worldline 2 | `./wl raw-echo capsules/diff --audit` |
| Compare optimization candidates and run the storage experiment | `./wl lab` and `./wl cycle` |

Commands return 0 for success in the stated scope, 1 for a disagreement and 2 for
incomplete input or evidence. Forwarded tools retain their exit codes. Local repo checks can
list pending evidence. `gate --release` requires complete Capsule C evidence and chest obligations.
`./wl coverage` lists every chest criterion. Unobserved criteria return 2 even when the narrower
pilot passed. `./wl coverage --full FILE` summarizes a full export for review. It helps separate
a coordinate effect from timing by matching the other three axes. Supplied evidence is never
promoted by this command. The optional
commit hook checks a copy of the Git index and runs the offline pilot there. It never fetches a JAR.
The Lab evaluates alternative implementations. The Chamber searches for observations that
separate them. An optimization winning a benchmark cannot promote itself.

## A chest as a Moment

[The Moment](../capsules/chamber/oracle/chest.json) defines ordered actions, seed context,
axes and one permanent regression. The server receives five units of item 4, metadata 0.
Move the stack to a chest, close or disconnect, optionally request a save, reopen, claim,
return to the hotbar and probe the slot again. Ticks 31–33, x coordinates 94–96, two storage
operations and three interactions give 54 combinations. The default greedy plan covers all 45
value pairs in nine rows and includes a tenth directed regression. Pair coverage cannot establish
higher-order coverage. The same seed and order reproduce the selection.

    ./wl plan --sample 6 --seed 123
    ./wl plan --all
    ./wl echo
    ./wl simulate --out /tmp/new-projection.json
    ./wl echo --candidate /tmp/new-projection.json
    ./wl echo --plant

`echo` audits the saved observations offline. `simulate` compiles the existing storage transfer
kernel in RAM and plays a restricted inventory projection in a child process. It assumes a full
stack transfer, an initially empty chest, the same stock on reopening and ordered viewers.
It models neither the server world nor disk, packet or timing behavior. Its candidate contains
the schema, game, variant and a case per script with axes and seven ordered observations.
Each point holds [hotbar total, cursor count] per observed actor. Only the depositor is sampled
at the first three points. The judge checks the exact winner as well as totals. It makes no claim
about hidden slots, drops, client state or whole-world conservation. `--plant` corrupts a copy
of an observation at a boundary with two claimants. Reduction searches subsets of the changed
axes and confirms the smaller witness against a separately captured reference. This is a test
of the judge. No duplication was observed in the original game.

## One Moment across capsules

`./wl compose` plays the same ten default scripts through a single shared chest and separate
player inventories. The child receives the scripts and optional fault, never the expected
observations. Every transfer consumes the state left by the previous operation.
The worker obtains the 65 by 65 compatible-stack transfer table from a separate C program
built with the two storage capsules. Each lookup uses a request of 64. The slots program
handles the other clicks.

    slots (pick up) -> transfer + allowance (deposit) -> reopen
      -> transfer + allowance (claim in order) -> slots (return and probe)

At seven checkpoints the parent checks the layout, calls the C material balance program and
compares each observed player's hotbar total and cursor with the recorded server response.
The two numbers per player in `expected` and `actual` follow that order. Before reopening,
the server sampled only the depositor. The ledger still counts every modeled player.

    ./wl compose --all
    ./wl compose --calibrate
    ./wl compose --plant order --out /tmp/new-handoff-report.json
    ./wl compose --case 13 --plant order --live
    ./wl plan --all --script 13

`--all` covers the 54 stored inputs. `--case` uses the zero-based index of that full plan.
`--live` repeats the selected inputs twice on the official and twice on the mapped server.
The parent checks oracle identity and trace equality. Keep game JARs local. Reports identify
the binaries, scripts and observations. `--out` only creates new files.

| Injected scheduling fault | First distinguishing observation |
| --- | --- |
| `order` reverses the two claimants at a chunk boundary | Tick 60. The total still balances but the wrong player gets the stack |
| `stale` gives both claimants the old chest contents | Tick 60. Both cursors get the stack |
| `loss` drops the saved chest on the way to reopening | Tick 59. The stock is missing before any claim |

The reducer tries simpler combinations of the Moment's axes against stored answers and
repeats the disagreement in a fresh child. The reduced report gives a replay command.
Append `--live` to it to ask the original game about that specific input. A demonstrated
fault returns 1. A selected case that never triggers the fault returns 2. Calibration returns
0 only when the unmodified run passes, each affected input fails for the expected reason
and all unaffected inputs stay clean. These are faults
injected into the experiment, never changes to game code or frozen observations.

The model is limited to item 4, metadata 0, five units, left clicks and no drops. Layout
and balance are checks on modeled state. The server comparison covers only the observed
values. Reopening uses memory. Use `./wl session` for the separate wire and restart test.

## Finding interactions in C

    ./wl compose --suggest
    ./wl compose --auto climate ground caves land terrain --suggest
    ./wl compose --auto climate ground caves land terrain --plan
    ./wl compose --auto climate ground caves land terrain --template --out /tmp/terrain-points.json
    ./wl compose --auto climate ground caves land terrain --observations /tmp/terrain-points.json

`--suggest` gives a short review. `--auto` selects at least two local capsules, or all of
them when no names follow. The scan uses Clang in syntax-only mode on copies in RAM.
It reads the production translation units and their capsule headers. Judges, broken
examples and game processes do not participate. The plan records source locations,
input digests, calls and access hypotheses. Changing a selected implementation or an
included capsule header invalidates the observation key. Use a fresh plan after edits.

Start with `shared_arguments`. In `land_chunk`, `climate_area` and `ground_chunk`
receive the address of the same `weather` variable. The next call to `caves_carve`
shares the writable byte buffer from `ground_chunk`. That suggests a handoff and two
write orders. Only one order occurs in the source. The other is an experiment.
`related_calls` gives a call site between capsules with related contracts. A shared
signature alone is weaker, especially for a broad type such as `world *`.

The scanner considers named records passed by value or through one pointer, and
records returned by value. A mutable pointer permits a write. A const pointer suggests
a reader. Raw buffers need the same variable in consecutive calls in one block.
The scanner does not follow aliases, infer callback targets, or prove a path executes.
Indirect calls remain visible. A parse error or missing source returns 2 with a partial
review and blocks recording and execution. A successful plan only means it was built.

Registered experiments keep their original scope. Every inferred interaction needs
external observations, even when the terrain comparison passes. For a reusable graph,
replace `capsules` with `"discover":["climate","ground","caves","land","terrain"]`
in a manifest and add `axes` and, where justified, `contracts` keyed by the resource
names in the plan (for example `c.climate.weather`). The scanner never assigns game
semantics such as conservation or a valid recipe delta. To keep only reviewed edges,
declare those explicitly in a separate graph. No command edits the registry.

## From contracts to playable Moments

    ./wl compose --moments --auto flower sand --plan --scripts /tmp/flower-sand
    ./wl moment capsules/play /tmp/flower-sand/*
    ./wl compose --moments --auto day snow --live
    ./wl compose --moments --auto play cells --all --live
    ./wl compose --moments --all --live --out /tmp/world-comparison.json
    ./wl compose --moments --case 0 --plan

The [generator rules](../capsules/chamber/oracle/world_moments.json) associate one trigger
and observable effect with each supported block. The planner uses the discovered world
resource to select triggers and combine different blocks in neighboring cells. It tests
both action orders, different delays, seeds, heights and chunk edges. A direct call from
the day cycle to the snow support check also enables a weather experiment with and without
precipitation. A shared type alone cannot select that experiment. When play calls the cell
setter, the planner tries placement, metadata-preserving placement, changing metadata
and use on the last valid cell and the first cell outside each of the six faces. It tries
each operation in both orders.

The pilot covers pairs of axis values per group. `--all` appends the remaining combinations.
`--case N` uses the zero-based index in that expanded plan. Keep the same capsule selection
and check the plan key when replaying. `--scripts` needs a fresh directory and writes only
the raw questions. Their block indices are specific to the current play palette.

Without `--live` the C tank runs twice, in opposite batch orders. Agreement alone leaves
the result unresolved (exit 2). `--live` also asks the original server twice through the
Java 8 tank. It checks the JAR and driver identity, exact checkpoint sequence, repeatability
and complete trace equality. Each targeted effect must be visible at least once per group.
A single dry control may therefore remain unresolved when replayed by itself.

`--out` keeps the per-question trace digests. A difference includes the script, first
divergent line, action, checkpoint, tick and field where identifiable. The verdict applies
only to those traces. The plan lists other interactions under `outside`. No graph edge is
certified by matching the public output. No command here updates the saved game answers.

## Declaring more than one chain

    ./wl compose --graph world --plan
    ./wl compose --graph terrain --all --live
    ./wl compose --graph world --template --out /tmp/observations.json
    ./wl compose --graph world --observations /tmp/observations.json

A graph can be `chest`, `terrain`, `world` or a JSON file. [World](../capsules/chamber/oracle/graphs/world.json)
is a planning example. Its built-in experiments run separately. Lighting, entities and pickup
are declared interfaces awaiting observations. A clean chest run and a clean terrain run still
leave the world result unresolved. The template is blank on purpose.

List a [registered action](../capsules/chamber/oracle/graphs/contracts.json) by name or give
a custom action its own name and resources. Names denote logical data, independent of C types.
Use the same resource name at both ends of a handoff. For example, save the following as
`flow.json` and run `./wl compose --graph flow.json --plan`.

```json
{
  "schema": 1, "game": "b1.7.3", "variant": "example",
  "capsules": [
    {"name":"source", "reads":[], "writes":["blocks"]},
    {"name":"illuminate", "reads":["blocks"], "writes":["light"]},
    {"name":"observe", "reads":["light"], "writes":[]}
  ],
  "axes": {"position":["edge","interior"], "tick":["same","next"], "players":[1,2]}
}
```

Each writer and distinct reader gives one directed handoff. Two writers give both serial
orders. Two readers need no ordering test. Missing sources and isolated actions keep the
result unresolved. Declare intentionally external resources in an `inputs` list. Each action's
outgoing handoffs depend on its incoming handoffs on other resources. Split independent actions
if this assumption does not hold. Feedback between actions can be described without enumerating
all paths. Use the axes to name the particular ticks or revisions under test.

The default plan covers every pair of axis values. `--all` uses the Cartesian product.
The planner accepts up to 12 axes and 4,096 combinations per graph. Axes apply to external
observations. The built-in experiments use their own cases. Planning does not run binaries or
judge anything. A manifest cannot load code or override a registered action.

### Recording an interaction

Use `--template` with the same graph and flags as the target run. Fill it from independent
instrumentation. Keep the plan key, axes, interaction names and actor order intact.

- A handoff records `sent` and `received` with a nonnegative integer `revision` and a
  nonempty JSON `value` such as a content digest. Both must match. In the example,
  `light:handoff:illuminate>observe` also records `parents["blocks:handoff:source>illuminate"]`,
  the blocks revision actually used. Reading revision 8 and calculating from 7 fails even
  if both messages arrived intact.
- Two writers record a serial schedule in `writes`. Each record names `by`, the revision
  it `read` and the revision it published in `commit`. Revisions must advance and the next
  writer must read the previous commit. Test both orders in separate runs at the same axes.
- Optional `contracts` map resource names to [capability profiles](../capsules/chamber/oracle/profiles.json).
  The template requests fields from the shared criteria catalog for each affected interaction.
  Include observed material and invariant identifiers where required. A profile cannot supply
  its own answers.
- Exit 0 covers the named comparisons only. Exit 1 reports observed mismatches, including
  the first affected axes and checks. Missing observations return 2 unless a failure was
  observed. Caller-supplied observations do not establish game provenance or change frozen
  answers. A changed plan requires a new template.

### Built-in scopes

The vanilla chest adapter uses the seven checkpoints above. The vanilla terrain adapter
builds the existing C program and runs its reviewed square and far-coordinate fixtures.
It then compares a 3×3 square with nine fresh single-chunk processes in reverse order.
`--all` compares 25×25 with 25 fresh 5×5 tiles, also in reverse tile order. `--live` asks
the official Java 8 stage twice, once in each coordinate order, and checks the trace's
16-hex-digit pre-growth hashes. The server stage has no mapped repeat here. The command
does not freeze answers. These end-to-end comparisons cover the selected chains within
their experiments. They cannot certify intermediate arrays, vegetation, lighting or loading
order in a full world. Use plain `./wl compose` for chest fault injection and reduction.

## Ask the game explicitly

Use the local checkout where Worldline 2 has built the server lockstep driver. In this workspace
the following environment is available in Ubuntu. Substitute your checkout on other machines.

    export WORLDLINE2="$HOME/work/m/beta"
    export WORLDLINE2_EVIDENCE="$HOME/work/m/fast"
    export GAME_JDK="$HOME/.local/share/jdk/8"
    export JAVA_HOME="$HOME/.local/share/jdk/21"
    ./wl doctor --live
    ./wl archive
    ./wl check --live --jobs 4
    ./wl echo --live --all --jobs 4 --out /tmp/new-full-suite.json
    ./wl simulate --full /tmp/new-full-suite.json
    ./wl coverage --full /tmp/new-full-suite.json
    ./wl persistence

`JAVA_HOME` is for tools such as the cached Java comparator. `GAME_JDK` is the pinned game
runtime. Each live case runs twice on the official server and twice on the mapped one, in
fresh processes and worlds. All four raw trace digests must agree. Check identity, script,
action receipts, tick continuity, end marker and observations before comparing pinned cases.
New rows must pass those checks and the inventory judge. A changed driver needs explicit
evidence review. `--out` creates a new proposal exclusively. Never replace the reference from
a candidate. Git holds [reference digests and observations](../capsules/chamber/oracle/chest.evidence.json).
Keep original archives, full traces and local test packs out of Git.

`persistence` writes a chest tile using each server and reads each file in fresh JVMs on
both sides. It checks slot, item ID and quantity for slots 0 and 26. This test covers NBT
serialization only. Use the wire experiment below for whole-world restarts and client observations.

## Full inventory and real process restarts

`./wl session --live` needs the Worldline 2 clientstep build (including its runner,
wire-launcher, wire-sync, wire-client, wire-headless and server classes), both local Beta
JARs, and the two JDKs above. The existing Worldline 2 wire tooling prepares temporary game
copies on JDK 21. Only the pinned game JVM executes them. The dedicated server and official
headless client communicate on loopback. Every world and process belongs to this experiment.
Never point the test at a user save. Both independent runs must match the frozen receipt.

The wire fixture starts with eight cobblestone in hotbar position 1. The client deposits
them, logs out and the server closes the world. A new server reads the committed save.
The harness interrupts that process after loading, before login. Another server and client
recover the stack and withdraw it. A final clean restart verifies the withdrawal. This tests
an interrupted restore, not a power loss in the middle of a write.

At each of 16 matching ticks the two sides report 27 chest slots, 36 player slots, four armor
slots and the cursor independently. The `slots` program computes each click from the previous
state. Indices 0–26 select the chest, 27–62 the player in hotbar-first order. Armor is read
only. Stacks retain item, metadata and count. The model supports left and right clicks on
compatible stacks of capacity 64, including swaps, splits and merges. The recorded game
session uses left clicks. The other moves have local calibration cases. Shift-click routing,
crafting slots, arbitrary item limits and mod-defined containers need their own contracts.

For 100 server observations the material balance includes inventory, cursor, storage and
loaded item drops. A separate chest with three stone in its final slot checks isolation.
Stability here means zero loaded dropped-item entities at three idle samples per leg. There
is no heap-stability claim. Boundary and multi-actor checks come from the separate 54-case
lockstep experiment. `./wl coverage` combines these complementary observations and lists
each source. It does not extrapolate every property to every input.

## A real mod pair

`./wl mods --live` runs the local ModLoaderMP server with the loader alone, A, B and both.
The two first-party Pack Doctor recipe probes are deliberately incompatible. Each configuration
runs twice in a new process. The judge requires matching script, archive, item registration,
workbench action and final hotbar observations. The expected result is a conflict (exit 1).
`./wl mods --live --calibrate` returns 0 only when it observes the reviewed conflict.
The live game uses Worldline 3's Java 8 pin. This is an independent run of the fixture,
not a reissue of a previous Worldline 2 seal.

    ./wl mods --live --pair worldline-probe-pd-mlmp-recipe-a-server worldline-probe-pd-mlmp-recipe-b-server

An optional `--pin FILE` selects a local W2 server PIN for `--pair`. Choose trusted mods.
This executes Java code. Supported inputs use one Beta ModLoaderMP jar overlay, local
hash-matched archives and no additional configuration. This probe tests one workbench input
and attributes its output by registered ID. If the pair does not produce comparable distinct
outputs, the answer is unresolved. Other recipes and loader families require separate adapters.

## Find work that already exists

Use `WORLDLINE2` for the built drivers and `WORLDLINE2_EVIDENCE` for the checkout that holds
the recorded traces. The latter defaults to `WORLDLINE2`. Keep the two choices explicit here.
The beta checkout can run the Java 8 driver but its archived vanilla PINs name Java 21.
The fast checkout has the reviewed Java 8 receipts. Mixing their results changes 38 server
answers on these revisions.

`./wl archive` checks 118 server cases and 136 client cases from the Java 8 checkout, without
launching the game. It checks both game JAR identities, game JDK, reviewed full receipts, case sets,
script headers, trace bytes and adjacent hashes. It also cross-checks six server results against
two independent official and two mapped runs per case stored in W3. It never substitutes an
answer from another JDK. Missing files or an unknown receipt are unresolved. A trace differing
from the reviewed answer fails. `./wl verify EVIDENCE TRACES` stays a raw server comparison
against the two directories provided. It does not select an archive or fill gaps.

`./wl inventory` lists Beta 1.7.3 evidence by variant and domain, the prior mod-surface census
and its most requested gaps. It reads adjacent digests and per-domain `traces.sha256` files.
Counts describe available inputs. They cannot certify a mod, its JDK or any behavior. Zero
is not a coverage claim for other evidence formats.
`./wl inventory --mods lazuli-loader stationapi` computes the exact four-way intersection
of script bytes for client and server. No common scripts means unresolved. A match establishes
only input availability. Check the variant configuration, JDK and chosen property before use.

## From a registry to obligations

`./wl discover EXPORT --contracts contracts.json` accepts the WorldKit TSV columns
`mod,id,meta,key,block_entity_class` from blocks.tsv and `class,inventory` from
block-entities.tsv. Keys are `mod:id:meta`. The optional contracts JSON maps those keys to
[profiles](../capsules/chamber/oracle/profiles.json). Save the output as machines.json.
A placed machine gets boundary and isolation checks. Non-game ownership adds compatibility.
The inventory flag adds stock checks. Declare energy, processing, redstone, persistence,
networking, orientation and allowed recipe deltas explicitly. Unknown entities remain visible.

    ./wl assess machines.json observations.json --machine example:42:0
    ./wl assess electric-furnace-example capsules/chamber/oracle/furnace.observations.json
    ./wl plan --mods example-a example-b

The second command uses illustrative data. The 30-machine import test is synthetic.
[The catalog](../capsules/chamber/oracle/catalog.json) names the required fields and
premises of all twelve families. A missing observation stays unresolved. Separate materials
need separate balances. The four compatibility observations compare a named invariant under
neither mod, A, B and A+B. `plan` and `assess` handle caller-supplied observations. They cannot attest their origin.
Use `mods --live` for the actual supported workbench experiment. WorldKit is a format adapter. Its version is not evidence
of Beta behavior.

## Reuse and improvement

| Source | Role here |
| --- | --- |
| World Studio | The method of explicit criteria, calibration and non-passing unknowns. No runtime dependency |
| Lazuli loadbot agent_duo, agent_duo_judge, ledger, registry and rules | Multi-actor ownership and accounting ideas. Its 1.2.5 cases stay separate |
| Lazuli WorldKit Catalog and Export | Registry TSV input format |
| Worldline 2 ModScan, GeneratedModInputs and machine-map | Prior inventory and hypotheses for future adapters |
| Worldline 2 lockstep | Local authority for the pinned server experiment |
| Capsule C storage, Echo, Lab and holdout | Transfer kernel, raw search, optimization and independent scoring |

Read [the project skill](../skills/worldline-c-idiomatic/SKILL.md) and the relevant shared
skill. Keep the initial held-out score separate from targeted regressions. To improve guidance
use `./wl propose NEW.json` to draft a change from the confirmed planted example. It does not
edit a skill. Use `./wl eval CONTROL.c CANDIDATE.c` for the trusted transfer exercise and
`./wl grade CONTROL.json CANDIDATE.json` for separately reviewed responses. Capsule C owns the
exercise, rubric and scoring instructions under evals. A change needs a gain on new withheld
tasks, no lost checks and human review. Keep changes to an existing judge separate from its
candidate and explain the decision with a `Judge:` trailer.

For `./wl cycle`, the workbench supplies the candidate and twelve reserved C variants to
the existing storage experiment in a temporary directory. It adapts the proposal step in
memory. The upstream script still runs the queue, scores the reserved set and calls the Lab.
If that step changes, review the Java adapter in `Evaluation.java` against the storage
experiment before using a new score. Direct commands in the Capsule C checkout retain
their own prerequisites.
