# Worldline 3

Worldline tests Minecraft Beta 1.7.3 and changes to it. The official game runs the
scenarios. Worldline records what happened and checks a candidate against reviewed
evidence. It ships no game or mod archives.

Start with the [architecture](DESIGN.md), the [command guide](docs/toolchain.md)
or [replaying recorded questions](docs/replay.md). The target for new work is the
original game with Lazuria Loader, with optional optimizations and mod packs.

Use the [Atlas](docs/atlas.md) to find prior experiments, evidence and open
questions. Build the [standalone proof runtime](docs/runtime.md) from this checkout.

## Where Playtest is

Playtest is the test runner for mods and servers that ships with Worldline: `playtest test` runs your specs and writes a
report. To use it, start with [your first spec](docs/playtest/getting-started.md) and the
[project layout](docs/playtest/project-layout.md). [What works today](docs/playtest/status.md) lists the rest.

The [Playtest source directory](capsules/suite/oracle/proofs/playtest) contains these components.

| Folder | What it is |
| --- | --- |
| [`api`](capsules/suite/oracle/proofs/playtest/api) | what a spec is written with: `PlaytestSpec`, `test`, `expect` |
| [`runner`](capsules/suite/oracle/proofs/playtest/runner) | the `playtest` command |
| [`gradle-plugin`](capsules/suite/oracle/proofs/playtest/gradle-plugin) | the same from Gradle |
| [`examples`](capsules/suite/oracle/proofs/playtest/examples) | specs to start from |
| [`acceptance`](capsules/suite/oracle/proofs/playtest/acceptance) | Playtest's own tests |

## Start locally

Linux x64 or WSL, Bash, Clang, GCC, Git, libjansson-dev, JDK 21, an executable /dev/shm and the
neighboring Capsule C checkout are required for the full offline pilot.
Set CAPSULE_C if the checkout is elsewhere. The [native command guide](docs/toolchain.md)
covers building with a local Jansson prefix, shared JVM workers and differential checks.

    ./wl doctor
    ./wl atlas status
    ./wl check
    ./wl gate

The pilot includes a deliberate recipe conflict. Its detector passes by finding the
conflict. A local gate can list unresolved work. Release requires ./wl gate --release.
To run checks on the staged tree at commit time, enable the repository hook.

    git config core.hooksPath .githooks

## Verify an external Java project

Export the [development kit](docs/sdk.md) into a new directory. A consuming
project owns its Playtest specs, inputs and reviewed answers. Its product and
the Worldline offline gate build independently of one another.

    ./wl sdk --self
    ./wl sdk /path/to/new/kit

With the reviewed Playtest distribution installed, run the exported
`playtest test` from the consumer root. Start with the [developer guide](docs/overview.md),
[native tools](docs/native.md) and [local setup](docs/sdk.md). See the
[first spec](docs/playtest/getting-started.md), [project layout](docs/playtest/project-layout.md)
and [compatibility table](docs/playtest/status.md) for Playtest.

## Use existing evidence

Follow the [runtime guide](docs/runtime.md) to build the tools and install
the private game inputs. Keep GAME_JDK separate from JAVA_HOME.

    ./wl runtime audit
    ./wl evidence
    ./wl proof protocol preflight

    ./wl archive
    ./wl inventory
    ./wl doctor --live
    ./wl replay terrain --live
    ./wl replay world --live
    ./wl baseline client --live local/client-run 4
    ./wl baseline server --live local/server-run 2

The archive command checks existing vanilla receipts. Replay asks the original
server again. Neither certifies a mod. The loader inventory distinguishes recorded
cases, linked input bytes and Java runtime compatibility. The [paired baseline](docs/baseline.md)
launches both sides on a common JVM version within each domain.

## Profile a change

The [profiler](docs/profiler.md) observes a running JVM and compares the
original and loader with matched instrumentation and uninstrumented controls.
Run the offline checks before collecting a live report.

    ./wl profile self --jvm
    ./wl profile lab client --live local/client-lab basics 2
    ./wl profile gate local/client-lab original local/client-lab loader tick_p99 10

## Explore a change

    ./wl plan
    ./wl echo --plant
    ./wl compose --calibrate
    ./wl compose --moments --auto flower sand --plan
    ./wl compose --moments --auto flower sand --case 0 --live
    ./wl coverage

Use separate commits for implementation and evidence changes. Record the reason
for a judge change in a Judge trailer. Keep raw traces, local worlds and archives
outside Git. This checkout contains private research history and has no public
release clearance.
