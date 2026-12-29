---
publish: true
title: Native tools and shared compilation
description: Reuse compiled Java inputs across projects and keep game observations independent.
status: stable
since: 2026-12-26
---

# Native tools and shared compilation

Install the [Worldline kit](overview.md) on Linux x64 or WSL. Check that
`bytecode.jar`, `probe.jar`, `wl`, `playtest`, `suite` and `SHA256SUMS` travel
together. Older v1 kits predate the compiler cache. The v1 label identifies
the projection protocol, so use the file list to check the kit generation.

## What runs where

| Task | Owner |
| --- | --- |
| Worldline plans, archive inspection, graph construction, criteria, comparison, calibration and control of experiments | Worldline 3 in C |
| Native launcher, runner validation, source and classpath keys, bytecode integrity, parallel projects and batch JSON | Worldline SDK in C |
| Per-project playtest.toml, Java class discovery, filtering, extensions, execution and test reports | Reviewed Playtest 0.3.1 JVM runner |
| Compilation and class loading | JDK, with the SDK compiler adapter for Playtest sources |
| Game, mod and probe behavior | Selected JVM and original artifacts |
| Shared stateless oracle queue, worker supervision, separate search directories and audits | Capsule C with a JVM host for each active Java worker |

## Reuse bytecode across worktrees

Use JDK 21 for Playtest. The runner and game artifacts remain local. In a
[project](playtest/project-layout.md) with a built product, run twice.

```sh
WL_CACHE_LOG=1 playtest test
WL_CACHE_LOG=1 playtest test
```

Look for `bytecode hit spec` on the second invocation. A changed Java source,
classpath artifact, toolchain or compiler mode creates a new entry. The owner
of a new key builds in a temporary directory and publishes it after validation.
Other processes wait for the same key. A corrupted entry stops the run. Move
that entry aside while no consumer is using it, then repeat. The default
private cache uses /dev/shm. Set WORLDLINE_CACHE to a separate directory
owned by the current user with mode 0700 for an isolated trial. There is no
automatic eviction. Cache entries are trusted local files.

The cache stores compilation output. Every invocation still runs the tests.
Use `WL_NO_BAKE=1 playtest test` to compare with the original runner compiler.
That path also supports projects requiring annotation processing. Independent
audits and historical game replays retain their sealed build procedures.

## Run a batch

Build each product beforehand. Use explicit directories or discover immediate
children with playtest.toml. Choose one through eight parallel projects and
a fresh path for the optional report.

```sh
playtest batch 2 --report /tmp/first-run.json ../aero-one ../aero-two
playtest batch 2 --under /path/to/worktrees
```

Each project runs in its own directory and keeps its normal reports. Batch
JSON records project paths, configuration digests and exit codes in input
order. The highest exit code wins. Check the [exit code guide](playtest/status.md)
before interpreting a failure. The batch is independent of the two fresh
recordings required by `wl check PRODUCT.jar DRIVER.jar`.

## Search in parallel

From a configured Worldline 3 checkout with the JVM proof tools built, use a
new output directory outside the source capsules.

```sh
./wl chambers capsules/diff /dev/shm/diff-search-01 2 2
```

This starts two searches with separate seeds and two seconds of exploration
each. Setup, mutation and direct audit take additional time. The C queue
uses libcrypto.so.3 and shares answers only for the same oracle namespace.
Use CAPC_JVM_CACHE to select a private cache for the queue. Only independent,
stateless questions can reuse the same JVM. Save, reconnect, client and
server comparisons keep their own processes. Review each lane's log and
proposed cases before changing the reference corpus.

## Interpret native portability results

The Worldline repository gate checks six C libraries and nine C programs on
synthetic inputs. In the Worldline checkout, follow the native infrastructure
section of `docs/toolchain.md` to collect an individual target result. No
persistent CI job is required. The release gate checks the source and workload
identity on each run. Link-only and emulated records keep the native result
open until the corresponding machine has run the workload.

Command timings include process startup and any child driver. They belong to
the measured CPU and workload. A clean run here covers the infrastructure.
The game, loader, mods, profiling agent and full kit need their own integration
runs. Use [Playtest](playtest/project-layout.md) for consumer scenarios.

## Run JVM experiments

A kit with experiment and experiment.sh runs project-owned JVM drivers
alongside [Playtest](playtest/project-layout.md). Keep those drivers in
src/playtest/lab. They stay out of the product and the spec discovery path.
The native controller calls the driver in fresh processes. The launcher
records input hashes and raw samples under build/playtest. Missing completion
status means incomplete evidence.

Chamber replays a seed twice and requires the reference to catch a deliberate
defect. Lab compares three ABBA rounds and reports median and p99 batch
durations after warmup. Profile records a separate JVM through the Worldline
native agent. The project owns the input distribution and the meaning of
each timing. A local kernel measurement does not establish game performance.
See [Boron](https://github.com/lazuria-org/Boron/blob/main/docs/overview.md) for paired loader runs and
[Aero](https://github.com/lazuria-org/Aero/blob/main/docs/models.md) for a standalone model consumer.
