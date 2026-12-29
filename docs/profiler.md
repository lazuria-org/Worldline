# Worldline profiler

Run from Linux x64 or WSL with Clang, Bash, unzip, an executable /dev/shm,
Capsule C, GAME_JDK set to the prepared JDK 8 and JAVA_HOME set to JDK 21.
Live runs also require the [paired baseline](baseline.md) environment, including
the [private runtime](runtime.md). The profiler is independent of Lazuria Loader. It uses the
same C JVMTI agent on both sides. All meter flags are opt-in.

## Observe a game

    ./wl profile build local/meter
    mkdir local/play
    WL_METER="$PWD/local/play" java -agentpath:"$PWD/local/meter/meter.so"=observe ...

Use the player's usual JVM and launch arguments in place of the ellipsis.
For a game launcher set WL_METER to a new absolute directory in its
environment and put the agentpath argument in the game JVM options.
The resulting vm file is written on normal VM death. A crash, a forced kill
or an existing output path cannot yield a fresh complete report.
The observe agent samples the top Java frame of each runnable platform
thread about every 25 ms. It also records thread starts and ends, monitor
blocking samples, GC event intervals and optional hardware counters.
No proof driver or loader is required for this path.

## Measure a reviewed case

    ./wl profile self
    ./wl profile self --jvm
    taskset -c 4,6 ./wl profile observe client --live local/observed basics 2
    taskset -c 4,6 ./wl profile lab client --live local/client basics 2
    taskset -c 4,6 ./wl profile lab server --live local/server arrow-explosion 2

Choose logical CPUs available on the host. Use a quiet machine and a new
destination each time. See the [client](../capsules/paired/oracle/client.tsv)
and [server](../capsules/paired/oracle/server.tsv) lists. Each round runs two
ABBA batches, one with and one without the profiler. Order alternates between
rounds. One round costs eight fresh game launches. The default two rounds
produce four observations per side per condition. The supported range is 1 to
12. One round is diagnostic only.

Lab samples every 5 ms. A Java instrumentation adapter marks only Worldline's
proof driver call sites in the game process. It uses the ASM copy in the
pinned JDK, so test a new toolchain with self --jvm first. The selected class
names and call sites are specific to the reviewed drivers. No original game
class is rewritten by these probes.

| Span | Measured interval |
| --- | --- |
| Server tick | From tickWorld through tickTail, including input and network work in between |
| Server chunk | One preload call including its lighting drain |
| Client tick | From clock advance through the afterTick hook |
| Client frame | From frameEnd through the end of frame housekeeping in the headless driver |

These boundaries exclude most proof reporting. They include any driver work
inside the marked region and warmup. The first tick is retained. A headless
frame cannot measure screen presentation, GPU time or actual FPS. Some
server scripts have no preloads. A missing measurement is never zero.

## Read a report

Each directory contains summary.json, values.tsv, ticks.tsv, input.script,
the paired identities, raw observations and a receipt. Keep the directory
unchanged. Put any exported reports outside it. The collector records the
original JAR and class digests in identity. For cross-run comparison runtime
also records generated JAR contents without ZIP timestamps, the mapping
artifact referenced by the remapper's scratch path, JVM binaries, CPU and
affinity, and the profiling tools. The receipt detects local changes and
partial copies. It is not an independent signature.

- The clean and instrumented trace digests must match within and across runs.
  Listed inputs additionally require the historical loader digest. Generated
  prefixes use the fresh original as the authority. Repeatability and matching
  input bytes are required for both.
- The overhead field compares the two process medians. A negative delta can
  result from scheduling and warmup. Inspect the raw ranges. The outer time
  includes launch, instrumentation, driver work and shutdown.
- Each run reports nearest-rank span percentiles, cumulative span time and
  allocated bytes on the simulation thread via ThreadMXBean where supported.
  There is a limit of 262144 total spans per launch. Overflow, malformed rows
  and missing ticks or frames invalidate the report.
- JVMTI allocation counters have different scopes. Java 8 VMObjectAlloc
  observes VM-originated allocations. Java 21 SampledObjectAlloc samples
  objects at a 128 KiB mean interval. Neither counter represents the total
  allocated heap. Contention covers completed contended monitor acquisitions.
- Hot methods are ranked by runnable top-frame samples. Estimated thread time
  is the count times the mean sample period. Runnable native waits can appear.
  This is neither exact per-call time nor a CPU-time attribution. Raw vm files
  retain the method table, the dropped sample count and the actual timings.
  The bounded table holds up to 4096 distinct signatures.
- Linux perf counters cover user-mode work on the starting thread and its
  inherited descendants. The raw files retain time enabled and running.
  Unavailable counters remain null with errno. Only uninterrupted counter
  coverage is eligible for a gate. No change to host permissions is required.

## Gate a change

    ./wl profile gate local/client original local/client loader tick_p99 10
    ./wl profile gate local/client original local/client loader wall_us 10

The final argument is a percentage allowance from 0 to 1000. Select a reviewed
reference explicitly. The command never promotes the candidate. Each side
can come from a different directory with the same runtime, mode, round count,
script, expected answer and trace. It rejects self-comparison and changed
receipts. At least three values per side are required.

The [latency capsule](../capsules/latency/capsule.h) passes only when the
largest candidate observation fits the smallest reference plus the allowance.
It fails only when the smallest candidate exceeds the largest allowed reference.
Any overlap is unresolved. The bounded proof covers zero tolerance over all
admitted ranges. Nonzero allowances have executable boundary controls.

| Metrics | Unit |
| --- | --- |
| wall_us, rss_kib | Uninstrumented elapsed microseconds and peak child KiB |
| instructions, cache_misses, gc_ns | Whole instrumented VM counters and GC interval nanoseconds |
| contention_ns | Lab monitor acquisition wait nanoseconds |
| tick_p50, tick_p95, tick_p99, tick_p100 | Lab nanoseconds per run at the specified percentile |
| chunk_p50, chunk_p95, chunk_p99, chunk_p100 | Same for server preload |
| frame_p50, frame_p95, frame_p99, frame_p100 | Same for client frame |
| tick_bytes, chunk_bytes, frame_bytes | Total simulation thread bytes inside the named phase |

## Find and repeat a slow tick

    taskset -c 4,6 ./wl profile echo local/client loader 5000 --live local/spike 30
    taskset -c 4,6 ./wl profile search client loader 5000 --live local/sweep 30 basics basics-logic-only
    taskset -c 4,6 ./wl profile replay local/spike --live local/repeat

The example budget is 5000 microseconds and scanning starts at tick 30.
These are diagnostic choices. Set budgets from the workload before a search.
Echo reads an existing Lab report. Search chooses cases in the supplied order
and collects new Lab reports, stopping at the first repeated breach. Use
local/sweep/moment for the resulting replay. Each scanned case, reduction and
replay costs 16 launches at the default round count.

The temporal axis is a script prefix. The first tick above budget in every
repetition is the shortest observed prefix ending on that breach within the
searched range. Keep setup and all actions up to that tick, drop future timed
actions, and re-run the shorter script from scratch. A changed runtime, missing
observation, incompatible shortened script or unstable finding cannot yield a
Moment. This does not minimize arbitrary action subsets. Compare both sides
before attributing a spike to the loader.

The local Moment contains a rule, the source receipt and a new paired trial.
Search and echo return 0 for a confirmed proposal. No-hit or uncertain searches
return 2. Keep reviewed Moments in local evidence storage. To enforce one,
run replay on the same machine and toolchain. Gate and replay return 0 for
pass, 1 for a confirmed failure and 2 for unresolved evidence. Any behavioral
mismatch in the underlying paired launches also blocks the measurement.
A proposal never silently edits budgets or pushes game data into Git.

See [Measuring a loader mod](mods.md) for a loader-only control and development kit experiments.
