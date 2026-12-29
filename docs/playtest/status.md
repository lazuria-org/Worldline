---
publish: true
title: Playtest compatibility and evidence
description: Which examples run with Worldline 3 and which still need an adapter or a game.
status: stable
since: 2026-12-26
---

# Playtest compatibility and evidence

Use this page to interpret the recovered manual. The current reference
environment is Linux x64 under WSL with JDK 21 and the reviewed local
Playtest 0.3.1 distribution. A runner version, a documentation generation
and a native protocol version describe different things.

| Surface | What is established here |
| --- | --- |
| Public Java API | `org.lazuria.playtest.PlaytestSpec`, `Playtest.test` and `Expect.expect` run through the real CLI. |
| Project configuration | Root `playtest.toml`, the default Java spec path, a product JAR on the classpath and the disabled game runtime are exercised. |
| Reports | HTML, JSON, JUnit and name filtering are exercised in the Aero project. |
| Native launcher | The C launcher validates the runner, caches compiled classes and schedules independent projects. Playtest 0.3.1 owns the per-project configuration, Java discovery and reports. |
| Shared cache | Two Aero copies with identical inputs share a compilation. A changed spec invalidates its entry. A damaged class stops the run. See [the native tools](../native.md). |
| Native projections | The C judge compares complete observations twice and keeps unstable or missing input unresolved. |
| Gradle plugin | The older repository includes plugin sources. The current Aero build uses the CLI. No Gradle publication or compatibility check is claimed. |
| Scenario and declarative check discovery | The archived writing guides describe proposed surfaces. This integration exercises Java specs. It does not certify automatic discovery of `.scenario` or check TOML files. |
| Game clients, server, rendering and timing | Aero's seven specs run without the game. Its separate [desktop consumer](https://github.com/lazuria-org/Aero/blob/main/docs/models.md) measures live client render callbacks and checks pixels on five platforms with and without Boron. Server behavior is outside that comparison. |

The [old Java reference](https://github.com/lazuria-org/LazuriaDocs/blob/e7e24b4244256cb89d25efcc77fe0889de064158/recovered/archive/worldline-2/docs/reference/playtest/api-reference/java-api.md)
still lists `worldline.test.WorldlineSpec` and `src/test/java`. For new work
follow the [working example](getting-started.md). The
[first scenario](https://github.com/lazuria-org/LazuriaDocs/blob/e7e24b4244256cb89d25efcc77fe0889de064158/recovered/archive/worldline-2/docs/guides/playtest/getting-started/first-scenario.md)
explicitly marks its format as planned. Use the [capability matrix](https://github.com/lazuria-org/LazuriaDocs/blob/e7e24b4244256cb89d25efcc77fe0889de064158/recovered/archive/worldline-2/docs/reference/playtest/capability-parity.md)
for engineering leads and verify each capability on the installed version.

## Exit codes

`playtest test` returns 0 on success, 1 through 100 for required failures
and 101 for a fatal error or a pre-test stop. The installed native
`wl check PRODUCT.jar DRIVER.jar` returns 0 on agreement, 1 on stable
disagreement and 2 when it cannot decide. Always keep the producing command
alongside a recorded exit code.
