# Worldline b1.7.3 developer guide

Use `./wl` from this checkout on Linux x64 or WSL. The launcher resolves the neighboring
Capsule C checkout or `CAPSULE_C`. Changes to game evidence and game-specific decisions live
here. The generic judges, skills and Lab have one owner in Capsule C. There is no installed
service. Use JDK 21, Bash, Git, Clang, GCC and executable temporary storage under `/dev/shm`.
The [native CLI](../capsules/chamber/oracle/native/main.c) plans scenarios, reads
the archive, inspects graphs, runs the criteria, compares traces and orchestrates
live proofs. Install libjansson-dev or set WL_JANSSON to a prefix containing its
headers and static library. The build also checks the local prefix
`~/.local/share/worldline/jansson-2.14/usr`. Its content-keyed binary is built
once under a private /dev/shm directory. Offline plans and verdicts work without
a running JVM. JAVA_HOME selects the JDK 21 tools. GAME_JDK selects the game
JDK. Live wire preparation uses unzip to hash classpath content independently
of generated ZIP timestamps. The official game runs with its original runtime
inputs in a fresh process.

## Find an earlier proof

Use [Atlas](atlas.md) for knowledge queries, coverage units, historical evidence
and regeneration. See the [runtime guide](runtime.md). Start with `./wl atlas context chest`.
Use `./wl archive` to check reviewed traces and `./wl baseline` to run the loader.

## Check the native infrastructure

Run the [target suite](../capsules/wl/oracle/targets/run.sh) from the root, with a fresh
output directory for each invocation. The commands below are independent. Run each native
test on the named machine using Clang. For Windows x64 use WSL, Zig 0.14.1 and an NTFS
output directory. WSL launches the PE executables directly on Windows.

    bash capsules/wl/oracle/targets/run.sh linux-x64 /tmp/wl-linux
    bash capsules/wl/oracle/targets/run.sh linux-arm64 /tmp/wl-linux-arm
    bash capsules/wl/oracle/targets/run.sh macos-x64 /tmp/wl-intel
    bash capsules/wl/oracle/targets/run.sh macos-arm64 /tmp/wl-apple
    bash capsules/wl/oracle/targets/run.sh windows-x64 local/wl-windows

On Linux x64, these optional checks use Zig and, for ARM, qemu-aarch64-static.

    bash capsules/wl/oracle/targets/run.sh linux-arm64 /tmp/wl-arm-emu emulated
    bash capsules/wl/oracle/targets/run.sh macos-x64 /tmp/wl-intel-link link
    bash capsules/wl/oracle/targets/run.sh macos-arm64 /tmp/wl-apple-link link

The six libraries and nine commands use synthetic data and a small C driver. Two separate
rounds must match the reviewed transcript. Only wall time and peak memory values vary.
Inspect the platform, compiler version, final TSV line and outputs before replacing a row
in [targets.tsv](../targets.tsv). The initial collectors used Clang 18 on Linux x64 and
Zig 0.14.1 for the other binaries. The release gate requires matching native executions
on all five targets for the same source and probe. Any production source, contract, platform
adapter or probe edit invalidates the set. Keep receipt changes separate from candidates,
with the reason and provenance in the judge commit. No hosted workflow is required.

This scope excludes the full SDK, profiler integration, JVM, mods, loader and game.
Use the separate live profiles and Playtest scenarios for those claims.

Each command also has a short independent workload in `oracle/work.sh`. On a quiet
reference machine, run `./capc time capsules/ask` to compare complete process time.
The benchmark includes driver startup. It uses synthetic answers. An initial time
can be recorded with `./capc record capsules/ask --time-only`. Keep separate records
for different workloads and CPUs.

## Reproduce the migration checks

With the private runtime installed, run the following from this checkout.

    bash capsules/chamber/oracle/native/parity.sh
    bash capsules/diff/oracle/performance.sh
    ./wl check --live --jobs 4

Parity reads the old CLI from commit f3e0ef2 into temporary storage. It checks
stdout and exit status against [45 commands](../capsules/chamber/oracle/native/commands.txt).
Only four implementation digests and the project skill's absolute path are
normalized. Error wording on stderr is diagnostic. The timing experiment checks
all 3,345 rendered reports on each iteration against the recorded corpus. It
warms each kernel 20 times and prints the minimum, median and maximum in ms
over 15 iterations, for three processes per language. Process peak RSS includes
warmup, input loading and VM overhead. The README of the [development kit](sdk.md)
covers a separate end-to-end Playtest benchmark.

## Concurrent Echo Chambers

    ./wl chambers capsules/diff /dev/shm/wl-experiment-1 2 2

Use a new output path outside the source capsule tree. The last two numbers
are parallel searches (1 through 8) and exploration seconds per search. The
Capsule C queue needs JDK 21 and libcrypto.so.3. Each lane gets a private copy
of the graph and a different seed. Each worker reuses its JVM for independent
questions. All lanes share a bytecode namespace and validated answers. A
direct audit runs before each lane can succeed. Inspect the search logs and
the proposed cases in the lane directories. Publication is a separate review.
Keep save, reconnect, mod, client and server experiments in disposable processes.
The frozen replay drivers and the independent audit retain their original
compiler invocations and fingerprints. The SHA-256 oracle uses the JDK provider.
Review the answer identity when the provider or version changes.

Use `./wl situations world 200 1 FOLDER` for deterministic exploratory questions. The folder
must have unused output names. `./wl unpack FILE FOLDER` extracts questions from historical
framed case files into an existing directory. Neither command grants evidence status.
The native questions program also supplies seeded sample indices to the older planner.
Use the [paired baseline](baseline.md) for current same-JVM comparisons with Lazuria Loader.

For a native sampling agent, measured driver spans, budget comparisons and
temporal Echo Chamber searches, follow the [profiling guide](profiler.md).
For a Java project, export the [consumer kit](sdk.md). Run `playtest test`
from the consumer's root for specs and reports. The kit's `wl check` checks
a pair of native observations. The repository launcher `./wl check` checks
Worldline itself. Keep the two entry points distinct.

## One working loop

| Task | Command |
| --- | --- |
| Check paths and versions of the game reference | `./wl doctor` or `./wl doctor --live` |
| Find the seven skill files and read one | `./wl skills` and `./wl skills worldline-c-idiomatic` |
| Work on a capsule | `./wl fast capsules/chamber` or `./wl watch capsules/diff` |
| Compare fresh headless JVMs | `./wl baseline client --live local/client-run 4` or `./wl baseline server --live local/server-run 2` |
| Check the vanilla archive against reviewed Java 8 receipts | `./wl archive` |
| Inspect the criteria, Moment and selected cases | `./wl catalog` and `./wl plan` |
| Inspect a lockstep input | `./wl plan --script 0` |
| Test the pilot, storage judge and conflict calibration | `./wl check` |
| Run the composed chest experiment or its three negative controls | `./wl compose --all` and `./wl compose --calibrate` |
| Look for new interactions in production C | `./wl compose --suggest` or `./wl compose --auto diff sealed --suggest` |
| Select world Moments by subject | `./wl compose --moments --plan` or `./wl compose --moments --auto day snow --live` |
| Discover interactions or prepare observations | `./wl compose --graph world --plan` and `./wl compose --graph world --template` |
| Audit all scoped chest obligations | `./wl coverage` |
| Check the official wire session | `./wl session` or `./wl session --live` |
| See the intentional recipe conflict or test the detector | `./wl mods` or `./wl mods --calibrate` |
| Judge the repository and require complete evidence for release | `./wl gate` and `./wl gate --release` |
| Compare traces or verify an evidence directory | `./wl diff EXPECTED ACTUAL` and `./wl verify EVIDENCE TRACES` |
| Queue official server situations in order | `./wl ask KEPT SITUATION...` |
| Audit raw comparator answers using the JVM comparator | `./wl raw-echo capsules/diff --audit` |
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
return to the hotbar and probe the slot again. Ticks 31?33, x coordinates 94?96, two storage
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
    ./wl compose --auto diff sealed --plan
    ./wl compose --auto diff sealed --template --out /tmp/points.json

C discovery follows the declarations of active capsules. Source locations, shared arguments,
and direct calls are hints to review. A shared buffer or type alone cannot establish a game
interaction. Missing capsules or an incomplete scan keep the result unresolved. Changing a
source invalidates its observation template. The inventory of C calls is independent of the
[world test subjects](../capsules/chamber/oracle/world_moments.json).

## From questions to playable Moments

    ./wl compose --moments --auto flower sand --plan --scripts /tmp/flower-sand
    ./wl compose --moments --auto day snow --live
    ./wl compose --moments --auto play cells --all --live
    ./wl compose --moments --plan --all
    ./wl replay world --live

In Moment mode, `--auto` selects named subjects from the test catalog. The actors are
flower, sand, redstone_ore and snow. Their partners include play, cells, day and drop.
The day and snow pair adds weather questions. The play and cells pair checks both sides
of the six boundaries of the observation volume. A subject name has no corresponding
game implementation here.

Planning emits questions only. `--scripts` needs an unused folder. Use `--case` with
the same selection to repeat one case. The full plan reproduces the 1,224 reviewed
scripts byte for byte. The native runner checks two official executions against the
reviewed answers. The Moment driver also requires complete checkpoints and evidence
of each requested effect somewhere in its group. A lone dry control can therefore
remain unresolved. Without `--live`, execution reports missing game observations.
See the [replay format and limits](replay.md).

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

The chest adapter uses the seven checkpoints above. The terrain adapter checks a 3 by 3
square, or a 25 by 25 square with `--all`, at seed 17320110707 on the official server.
Its observation is the pre-growth digest for each chunk. This gives no verdict on later
population, lighting or the individual stages in the declared planning graph.
The separate full terrain replay also checks one far coordinate.

## Ask the game explicitly

Install the [private runtime](runtime.md) in Ubuntu or WSL. Use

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

`./wl session --live` uses the installed clientstep build (including its runner,
wire-launcher, wire-sync, wire-client, wire-headless and server classes), both local Beta
JARs, and the two JDKs above. The JVM wire driver prepares temporary game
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
state. Indices 0?26 select the chest, 27?62 the player in hotbar-first order. Armor is read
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

## Pipe transfers between mods

`./wl routes mango` expands an explicit source, receivers and six faces into twelve
experiments. Pass a JSON manifest instead to join different mods on exact offered and
accepted material IDs. Add axes for more conditions. The planner covers pairs per route,
or every combination with `--all`. Only the reviewed Mango plan has a live driver.

    ./wl routes mango --template --out local/template.json
    ./wl routes mango --live --out local/mango-run
    ./wl routes mango --observations local/mango-run/host1.json --reference local/mango-run/solo1.json

For live runs, set MANGO_GAME to a prepared Mango Pack Volume 3 .minecraft directory with
its mods, jarmods, JarModAgent, lazuli-jarmods.jar and settings. Set LAZURIA to a built
LazuriaLoader 0.1.0 checkout (client, launch, nullgl, named game, mappings and dependencies),
MANGO_LIBS to the launcher's cached library directory and GAME_JDK to Java 8.
Use JDK 21 tools, Bash, unzip and tar. Only run trusted packs. Leave loopback port 28973
free. Four new game processes use temporary worlds. The probe warms up the game, loads
the fixture chunks explicitly and disables host chunk unloading during the transfer. The command retains local logs, input
hashes, raw observations and report.json in a new directory. Keep them out of Git.

Each run injects one iron ore through the BuildCraft 2.1.1 API into two cobblestone pipes
per route. Solo observes after each client tick. A test-only Lazuria adapter samples
the dedicated host at CLIENT_TICK after the world and entities advance. The host
must provide this event once per tick. A skipped or duplicate world time after
injection invalidates the capture. Count the destination, other slots, pipe
contents and drops after 240 world ticks.
An empty chest must receive the ore. An unpowered IC2 1.00 macerator is compared against
singleplayer on the same loader, with slot 0 as the input. A matching ejection can pass
equivalence. Read `outcome` to learn whether delivery worked. First arrival is diagnostic.
The two runs on each side must agree including arrival time. An incomplete run, changed
registry, missing reference or unstable answer cannot approve a live comparison.
The host has no connected guest. This does not cover extraction, Logistics Pipes, rendering
or an unmodified singleplayer loader baseline.

For supplied observations, use the plan and case objects from the template. Supply the
same nonempty input identity in both files and record the actual injected quantity, readiness
and elapsed ticks. Use zero for first arrival when nothing reached the input. With
`guest: true` supply guest and host observations at the same revision. A different revision
is unresolved. Policies are `deliver` (all units stored), `reject` (no observed input
arrival and no remaining inventory) and `reference` (equal terminal counts). Supplying a
reference also checks the other policies against its settled state. This offline mode
assesses the submitted rows only. Use the live report to require repeats and input hashes.

### Comparing a whole pack with an added mod

    ./wl routes mango --matrix /private/pair --out /private/report.json

Use sibling `control` and `candidate` directories from two fresh live
runs. The matrix re-reads the four observation streams under each arm.
It checks the complete input lists and accepts exactly one additional
`pack/mods/worldline-candidate.jar`. The candidate hash appears separately.
The judge compares solo against host and control against candidate in
both modes. It checks registry identity, repeats, material balance and
the first observed input tick. Arrival drift alone is unresolved.
A changed route outcome fails on a stable comparison. This evaluates
supplied observations. Keep the launch logs and the actual mod witness.
There is no connected guest in this profile.

## Verifying transfers with a connected guest

    ./wl peer /private/remote-run --out /private/peer.json

Use the directory printed by Boron's `./boron remote mango`,
`./boron remote silver` or `./boron remote logistics`. Keep `inputs.sha256` and both host and guest
logs from each of the control and candidate launches. The runner uses
two separate local JVMs and a loopback connection for each arm.

The guest must open the chest observed by its host, receive one unit,
move it into inventory and put it back. The guest waits for the host to
acknowledge each state through a block update. The judge checks the login,
the three observations at both ends, the empty cursor, four moves with
zero conservation violations, activation witnesses and a clean host stop.
A local inventory prediction alone cannot satisfy these checks.

Mango feeds the chest through two transport pipes. A second pair feeds
one ore through the top of an unpowered macerator during the same visit.
The host must observe one unit in the input, no other occupied slot and
nothing left in the two pipes before the guest finishes. A chest-only
Mango log cannot satisfy this check. Silver starts with a direct chest
deposit.

The separate logistics profile requires the Silver transport, Logistics
Pipes 0.2.5B and the logistics fixture marker in the input manifest.
It verifies the provider, three basic routers and two request pipes.
The observer numbers the chest endpoint 0 and the next two routers 1
and 2. Number 3 is the provider. The machine branch leaves router 2
through 4 and ends at 5. During each order the host records a bit for
each pipe that actually carried an item. The expected paths use bits
3, 2, 4, 5 for the machine and 3, 2, 1, 0 for the chest.

An unavailable order must leave all balances untouched for 40 ticks.
The host then requests one iron ore per destination through the mod API.
It checks slot zero of an unpowered machine, the chest, the remaining
stock and all six pipes. A guest uses the chest menu after delivery.
This covers one connected guest. It excludes GUI ordering, processing
and concurrent writers. Retain the raw logs privately to rejudge the run.

## Measuring simultaneous travel

    ./wl expedition /private/expedition --out /private/travel.json

Use the output directory of `./boron expedition`. Keep the input hashes
and all logs for one profile together. The default profile uses eight
logs. Two and four scripted clients each travel
320 blocks over fresh terrain, once per seed and arm. The official
dedicated server runs with Java 8 on loopback. Separate local worlds
use seeds 173 and -173. The runner sets the starting positions before
the timed interval and checks the positions every tick.

The judge requires a login and received chunk packets per guest, no
position correction, all 320 tick samples, the same new chunk coordinates
and a saved server. It rejects discarded lighting updates and mismatched
forecast witnesses. It recomputes the timing summaries from tick samples.
`ticks_with_generation` contains the subset that generated new terrain.
`busy_ns` sums server tick work. Divide `tps_milli` by 1,000 for the
effective rate over elapsed wall time, including pacing. `comparable`
describes the paired workload. A faster result still needs interpretation
and repetition. This command makes no claim about rendered frames or
the equality of all blocks in populated worlds.

The same judge reads the following additional profiles. The runner
records the profile in the input manifest. Older default traces without
a profile or diagnostics retain their original report format.

| Boron command | Workload | Expected comparison |
| --- | --- | --- |
| `./boron expedition 8` | Eight independent routes on both seeds | Original and Classic, 2,080 fresh chunks per run |
| `./boron expedition 50` | Fifty guests on seed 173, first together and then separated | Original and Classic, 260 and 13,000 fresh chunks respectively |
| `./boron expedition gc` | Four independent routes on seed -173 with Flight Recorder | Classic under Serial GC and G1, 1,040 fresh chunks each |

For the larger groups, both arms use G1 and a 2 to 6 GiB heap. The
collector comparison keeps the default 1 GiB to 2,300 MiB heap.
`terrain_lanes` counts distinct strips of generated terrain. The
collector comparison uses `serial` and `g1` in place of `control` and
`candidate`. The judge checks the reported collector, six visible
processors, lane count and one ordered diagnostic sample per tick.
`peak_heap_bytes` is the highest sampled JVM heap use, including
the guests. The samples track tick thread CPU and collector time
in a window that includes pacing before the tick. The largest GC
window and the slowest tick may be different. Check for clock jumps
before aligning a flight recording with UTC tick timestamps. A VM can
adjust its clock during a run. Tick durations and elapsed time use a
monotonic clock. Keep recordings and logs out of Git.

## Replaying travel stalls

    ./wl stalls /private/run1/stdout --repeat /private/run2/stdout --limit-ms 100 --out /private/stalls.json

Capture the fixed 128-block desktop route twice in clean processes using
copies of the same starter, JDK, driver, build and video options. The
tool reads the original 360 frame rows, verifies their order, their
maximum duration, the 60 ticks and the completion marker. Save the run
manifests alongside the report. Matching the hardware and fixtures is
the caller's responsibility. Supplying the same log twice is rejected.

The default threshold is 50 ms inclusive. The output preserves the trace
digests, every long frame, its replay prefix length, tick, UTC time,
upload volume and movement, submission and final wait costs. Run the
same input from the beginning through that prefix to revisit the event.
Recurrence requires the same frame index and dominant phase. These are
timing observations. A matching phase alone cannot identify a root cause.
An empty list describes only the recorded route.

The same command also reads one StationAPI `sceneN.tsv` file from a
960-frame Playtest lap. Use the same lap number, starting save, route,
warmup and previous laps in both sessions. Verify each driver's final
pass in its log. The table alone cannot establish that the session finished.
Do not mix a lap and a 360-frame travel log. A lap attributes a frame to
simulation, update or callback only when exactly one of them accounts for
more than half its duration. The counters may overlap. Unattributed
frames stay in the output and cannot establish a recurring phase.
Use the UTC timestamp to inspect the matching JVM recording.

    ./wl stalls first/scene12.tsv --repeat second/scene12.tsv --limit-ms 100

## Find work that already exists

The installed game and archive profiles have different driver identities.
The native launcher selects the correct one for each command. Keep the Java 8
and Java 21 receipts separate.

`./wl archive` checks 118 server cases and 136 client cases from the Java 8 archive, without
launching the game. It checks both game JAR identities, game JDK, reviewed full receipts, case sets,
script headers, trace bytes and adjacent hashes. It also cross-checks six server results against
two independent official and two mapped runs per case stored in W3. It never substitutes an
answer from another JDK. Missing files or an unknown receipt are unresolved. A trace differing
from the reviewed answer fails. `./wl verify EVIDENCE TRACES` stays a raw server comparison
against the two directories provided. It does not select an archive or fill gaps.

`./wl inventory` lists Beta 1.7.3 evidence by variant and domain, the prior mod-surface census
and its most requested gaps. It reads adjacent digests and per-domain `traces.sha256` files.
The loader-only variant inherits inputs from vanilla. Its reviewed receipts cover 19
server cases and 35 client cases. `loader_records` separates known answers, linked scripts,
missing names, changed traces and inputs eligible for comparison. To link a record, verify
the archived loader trace against its receipt and the script digest in that trace against
the current vanilla script bytes. The server recorder uses filenames `m1-world` and
`m2-inputs` for receipt IDs `world-only` and `generated-inputs`. Resolve these
two server aliases before checking the bytes. Only matching game JDKs can enter
the comparison here.
A new version of the receipt needs review. No link can substitute for a live test of the
current loader.

`./wl inventory --mods lazuli-loader stationapi` looks for common script inputs across
vanilla, each variant and both together. It returns 2 when neither domain supplies a
common input. A match describes availability. Confirm exact runtime, mod set and configuration
in the actual experiment.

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
| Installed lockstep | Local authority for the pinned server experiment |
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
If that step changes, review the [C adapter](../capsules/chamber/oracle/native/evaluation.h) against the storage
experiment before using a new score. Direct commands in the Capsule C checkout retain
their own prerequisites.
