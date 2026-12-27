# Playtest and the Worldline v1 development kit

A project owns its code, its test adapter, its Moments and its reviewed answers.
Worldline owns the recording protocol, repeated execution and the verdict. The
dependency points from the consumer's development build to an installed kit.
The product runs without the kit. The offline Worldline gate needs no consumer.

## Export once

Use Linux x64 or WSL, the Worldline checkout, Capsule C, libjansson-dev and JDK 21 to build it.
Choose a new directory. The exporter refuses to replace an existing kit.

    mkdir -p "$HOME/.local/share/worldline"
    ./wl sdk "$HOME/.local/share/worldline/v1"
    ./wl sdk --self

The resulting directory contains the native `playtest` and `wl` launchers, native `suite` judge,
`probe.jar`, the `bytecode.jar` compiler adapter and a checksum manifest. Copy the directory as a unit. Development
checks run with Bash, coreutils, a Linux x64 JDK and executable /dev/shm.
They require no compiler for C, neighboring repositories, server or network.
Set JAVA_HOME to JDK 21 for Playtest. The separate projection API targets Java 8.

Both `./wl check` and `./wl gate` exercise the relocated kit with a synthetic
consumer in a clean environment. The self-test builds a product without the
probe API, then a separate driver. A deliberate product mutation must fail.
A probe loaded from the product, a different projection, extra reference rows
and a missing driver must all stay unresolved. Keep concrete consumer scenarios
in their own repositories. Historical paired experiments can still select
external artifacts and reviewed receipts explicitly.

## Run Playtest in a consuming project

Set PLAYTEST_HOME to a prepared Playtest 0.3.1 distribution directory.
The default is `$HOME/.local/share/playtest/0.3.1`. Use `./wl runtime build` to generate
the [distribution](runtime.md) in this checkout's selected runtime.
Set PLAYTEST_HOME to its `distribution/playtest` directory. The CLI needs its self-contained
`worldline-test-runner-0.3.1.jar`. Keep it local. The
[launcher](../capsules/suite/oracle/playtest.c) checks its SHA-256 before
running it. A differently built artifact requires separate review.
The native tools and offline gate work without that distribution.

From the mod project with the kit directory on PATH, use

    playtest --version
    playtest test

The installed `wl playtest` and the checkout's `./wl playtest` forward the
arguments and preserve the current working directory and runner exit codes.
The root `playtest.toml` selects the runtime and product classpath. Write
Java specs under `src/playtest/java` using `org.lazuria.playtest.PlaytestSpec`.
The report goes to `build/playtest/report.html`. Use `[runtime]` with
`enabled = false` for an offline API spec. A game-enabled project can require
external artifacts, providers and downloads. The shared guide in
`lazuria-docs/docs/playtest/getting-started.md` includes a runnable example.

## Compare an optional native projection

1. Compile the product as usual. Keep its runtime classpath independent of the kit.
2. Compile a public class named `WorldlineProbe` in the default package into a
   separate driver JAR. Provide a public no-argument constructor and implement
   [worldline.Probe](../capsules/suite/oracle/Probe.java) with the product and
   `probe.jar` on the development classpath. Return a versioned projection
   name and one printable ASCII result for each input.
3. Run the installed CLI in the project root. The two arguments are trusted local
   Java artifacts. The test executes their code with the caller's permissions.

    "$WORLDLINE_SDK/wl" version
    "$WORLDLINE_SDK/wl" check build/product.jar build/driver.jar

The command reads two files in `src/playtest/resources/`. Keep source for
the separate driver in `src/playtest/probes/` so Playtest can compile
the ordinary specs without the native probe API. Earlier v1 consumers with
only `worldline/` receive a migration warning. Once `src/playtest/` exists,
both input files must come from the new location.
Use literal tabs between columns
and LF after every line. The first line in `moments.tsv` has three columns,
`worldline-v1`, `b1.7.3` and the projection name. Each following row contains
an ID and its input. In `expected.tsv`, the first line is `script ` followed by
the lowercase SHA-256 of the complete Moments file. Follow it with the same IDs
and their independently reviewed results. Never derive answers from the candidate.

At least one row is required. Use one to 64 lowercase letters, digits or hyphens
for names and IDs. IDs must increase in byte order. Inputs and observations
are nonempty printable ASCII fields. A whole row is limited to 4096 bytes
excluding LF. Change the projection name if its semantics change.

Two fresh JVMs each run one probe instance over all rows in order, with a
30-second timeout per process. A probe receives only the input field. Keep
observations deterministic and reset any scenario state as needed. The kit
records hashes of the JDK, artifacts, checks, inputs and both traces. Capture
stdout and the exit status together. Checksums detect file drift.
Run trusted code only. The working directories provide no security isolation.

| Exit | Interpretation |
| --- | --- |
| 0 | Every row agrees with the reviewed reference in both recordings |
| 1 | Both complete recordings agree and disagree with the reference at a named case |
| 2 | The experiment is incomplete, unstable, malformed or incompatible |

The kit compares exact projections. A passing value check alone establishes
neither game fidelity, graphical equivalence nor performance. Live game drivers,
distributions and search remain separate capabilities in the main CLI.

## Shared compilation and batches

The installed executables use C for artifact checks, scheduling, bytecode
reuse and the two-recording projection protocol. Inside the pinned 0.3.1
runner the JDK 21 [compiler adapter](../capsules/suite/oracle/Bytecode.java)
redirects only source compilation. Playtest keeps ownership of playtest.toml,
JVM class discovery, extensions, execution, filtering and its HTML, JUnit and
JSON reports. Use `WL_NO_BAKE=1 playtest test` for a control run with the
unmodified compiler path, including projects that require annotation processors.
The cached compiler disables annotation processing and implicit JDK options.

    WL_CACHE_LOG=1 playtest test
    playtest batch 2 --report /tmp/trial.json project-a project-b
    playtest batch 2 --under /path/to/worktrees
    WORLDLINE_SDK=/path/to/kit bash capsules/suite/oracle/benchmark.sh ../aero

The batch discovers immediate children with playtest.toml, or accepts explicit
project roots. Build their products first. Each project runs with its own working
directory. The optional new JSON file records the ordered project paths, config
digests and individual exits. The batch returns the largest code, with 101 for
a lost child or a changed configuration. Use the full path to the installed kit
when invoking the benchmark from Worldline. It compares the pinned runner with
the native launcher in temporary Aero copies. Only report duration is normalized.

For build scripts, `playtest bake MODE SOURCE_DIRECTORY NEW_OUTPUT [CLASSPATH ...]`
accepts product and driver (Java 8 JAR), spec (Java 8 classes), probe (tool JDK
classes), game and agent (GAME_JDK classes). For classes supply an empty output
directory. Source paths and ordered classpath contents, JDK identity, build mode
and compiler wrapper identity determine the key. Class files and JARs are
verified before and after copying. The default is a private directory under
/dev/shm shared across worktrees. WORLDLINE_CACHE selects an alternative
owner-only directory. There is no automatic eviction. A damaged entry stops
the run. Quarantine that key while idle and repeat. Compiled artifacts may
be shared. A successful spec or projection verdict is always recomputed.
