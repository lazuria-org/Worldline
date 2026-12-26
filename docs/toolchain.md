# Worldline b1.7.3 developer guide

Use `./wl` from this checkout on Linux x64 or WSL. The launcher resolves the neighboring
Capsule C checkout or `CAPSULE_C`. Changes to game evidence and game-specific decisions live
here. The generic judges, skills and Lab have one owner in Capsule C. There is no installed
service. The offline flow needs Python 3.10+, Bash, Git, Clang, GCC and executable temporary
storage under /dev/shm. C checks material balance and models stack transfers and slot clicks. Python assembles
experiments, drives the tools and evaluates observations. Java runs only for live answers.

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
running Java. It checks both game JAR identities, game JDK, reviewed full receipts, case sets,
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
