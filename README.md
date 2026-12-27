# Worldline 3

Worldline tests Minecraft Beta 1.7.3 and changes to it. The official game runs the
scenarios. Worldline records what happened and checks a candidate against reviewed
evidence. It ships no game or mod archives.

Start with the [architecture](DESIGN.md), the [command guide](docs/toolchain.md)
or [replaying recorded questions](docs/replay.md). The target for new work is the
original game with Lazuli Loader, with optional optimizations and mod packs.

Use the [Atlas](docs/atlas.md) to find prior experiments, evidence and open
questions. The guide also lists which workflows still use Worldline 2.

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
`playtest test` from the consumer root. See the shared guides in
`lazuria-docs/docs/playtest/` and the [local setup](docs/sdk.md).

## Use existing evidence

Set WORLDLINE2 to a built checkout with the game drivers, WORLDLINE2_EVIDENCE
to the checkout with the reviewed Java 8 archive and GAME_JDK to its pinned JDK.
Keep the game runtime separate from JAVA_HOME. See the [environment guide](docs/toolchain.md#ask-the-game-explicitly).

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
