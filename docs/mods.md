# Measuring a loader mod

Keep originally installed evidence read-only. Build the loader, its reviewed
hazard list and the mod outside this project. Use immutable JAR paths for a run.
Supply a log line printed by the mod after registering its adapter.

    export WL_LOADER=/absolute/path/to/client-loader.jar
    export WL_LOADER_HAZARDS=/absolute/path/to/loader-hazards.tsv
    export WL_MOD=/absolute/path/to/mod.jar
    export WL_MOD_WITNESS='BORON_READY client'
    export WL_MOD_EVIDENCE=BORON_
    export WL_MOD_HAZARDS=/absolute/path/to/mod-hazards.tsv
    ./wl baseline client --live local/with-mod 1 basics
    WL_COMPARE_LOADER=1 ./wl profile lab client --live local/paired-mod basics 2

A normal baseline compares the original game to the loader plus the mod.
The second command isolates the effect of the mod. In this mode the report
label `original` identifies the loader-only control and `loader` identifies
the loader with the mod. Check `profile` for this setting. Use a new directory
for each run. Repeat on the server with its own loader and witness.
A missing witness or a witness in a loader-only control invalidates the run.
A registration line does not prove a transformation ran. Inspect `activation/`
for the specific provider or renderer before interpreting a speed comparison.
The evidence filter must include the witness. The hazard file is only needed
when the proof agent encounters calls reviewed by the mod author.

With the [Mango setup](toolchain.md), set WL_MOD and WL_MOD_WITNESS to add a
client mod to the temporary copies for both solo and host. Run again without
those two variables for a control. Capture exactly 240 world ticks after the
transfer. A callback may arrive late, so the driver reads the original world
clock. A skipped final tick is unresolved. Unpowered machines and no connected
guest are part of the scope. The Silver pack uses different adapters and needs
its own test.

## JVM kernels in the SDK

Export a fresh kit with `./wl sdk NEW_DIRECTORY`. The executable `experiment`
and launcher `experiment.sh` are development tools. A project owns its
`src/playtest/lab/Experiment.java` driver and reference. Use a JDK 21 compiler
and set GAME_JDK to the runtime under test. Set WL_REFERENCE_JAR only when
the private game needs to be on the driver class path.

    "$WORLDLINE_SDK/experiment.sh" build/product.jar src/playtest/lab chamber tower 768
    "$WORLDLINE_SDK/experiment.sh" build/product.jar src/playtest/lab lab tower 768
    WL_PROFILER=/absolute/path/to/meter.so "$WORLDLINE_SDK/experiment.sh" build/product.jar src/playtest/lab profile tower 768

The driver takes mode, seed and case. It writes unsigned, decimal,
tab-separated integers with one newline per row. Keep diagnostics on stderr.

- Chamber asks for 128 rows numbered from 0. Report cohort number, expected
  result, observed result and result with a deliberate defect. Use direct
  mismatch counts for exact comparisons. Two fresh processes must agree on
  every field. At least one cohort must expose the defect. Record the seed
  and failing cohort. The driver owns the units and number of variations
  within a cohort. This finite check does not replace the capsule mutator.
- Lab launches three ABBA rounds in fresh processes. A is reference and B is
  candidate. Warm up inside the driver before recording 101 samples per
  process. Report sample number, nanoseconds and output fingerprint. Keep
  synchronization and transfer inside the timed region. A repeated
  fingerprint only checks consistency. Lab reports pooled medians and p99s,
  without a speed threshold. Inspect each fork and repeat on quiet hardware.
- Profile samples a separate candidate JVM with the native observe agent.
  Timing that run does not measure clean performance.

Read raw rows, input identities, and completion status in build/playtest.
Status 1 means disagreement. Malformed, missing, unstable or uncalibrated
evidence returns 2. Treat a missing status file as incomplete. The shell
launcher is for trusted local projects.
