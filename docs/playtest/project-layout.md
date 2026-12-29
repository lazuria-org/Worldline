---
publish: true
title: Project layout and ownership
description: Keep the shipped JAR, ordinary JVM tests and Playtest inputs separate.
status: stable
since: 2026-12-26
---

# Project layout and ownership

A project owns its test intent and expected answers. Keep Playtest inputs in
the same repository as the behavior they describe. An empty project only needs
the directories it uses.

| Path | Purpose |
| --- | --- |
| `src/main/java/` | Code compiled into the product |
| `src/test/java/` | Local JVM tests for algorithms, bounds and invalid input |
| `playtest.toml` | Project-level settings for the Playtest CLI |
| `src/playtest/java/` | Public behavior specs extending `org.lazuria.playtest.PlaytestSpec` |
| `src/playtest/resources/` | Test resources, including the optional native projection tables |
| `src/playtest/probes/` | Local convention for an optional Worldline v1 driver compiled separately |
| `build/playtest/` | Generated reports and artifacts, ignored by Git |

The Playtest CLI discovers Java specs under `src/playtest/java` by default.
A project can override the source directory with `specs`. The Gradle plugin's
resource root is `src/playtest/resources`. The separately compiled native
driver uses the same input area. The Playtest runner does not discover
native drivers as specs.

## Choose the smallest test that answers the question

- **Local JVM test.** Give the curve invalid keys and check its constructor.
- **Playtest API spec.** Exercise the public library through its packaged JAR.
  Use `runtime.enabled = false` when the spec requires no world.
- **Game-backed spec.** Observe the world, an interaction, a screen or a server.
  Record the applicable loader and runtime.
- **Repeated native comparison.** Check exact results from two JVMs against
  reviewed data. Keep the observer separate from the product.
- **Performance experiment.** Fix the workload, environment and reference.
  Keep timing claims separate from behavioral assertions.

## Move a Worldline v1 project

Move `moments.tsv` and `expected.tsv` together from the older `worldline/`
folder to `src/playtest/resources/`. Keep the bytes intact. Move the Java
driver into the project's separate probe source directory and update its
build command. A pre-migration checkout can still use the old data directory
when `src/playtest/` is absent. As soon as that tree exists the new location
is authoritative. A missing file results in an unresolved comparison.

See [Aero's working layout](https://github.com/lazuria-org/Aero/blob/main/docs/animation.md) and the
[archived configuration reference](https://github.com/lazuria-org/LazuriaDocs/blob/e7e24b4244256cb89d25efcc77fe0889de064158/recovered/archive/worldline-2/docs/reference/playtest/config-reference.md).
