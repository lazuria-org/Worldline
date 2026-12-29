---
publish: true
title: Worldline 3
description: Install the local developer kit, run Playtest and understand the limits of each result.
status: stable
since: 2026-12-26
---

# Worldline 3

Worldline runs experiments and compares observable behavior. Playtest is
the entry point for writing Java specs in a consuming project. Version 3
uses a [native launcher and shared compiler cache](native.md)
with the existing Playtest 0.3.1 runner. The optional native judge has
its own version, `worldline-v1`.

## Find evidence with Atlas

From the Worldline 3 checkout, use the built-in C reader to look up prior work
before writing a new Playtest case. Atlas runs from the CLI in that checkout.
The exported consumer kit keeps its existing Playtest commands.

```sh
./wl atlas status
./wl atlas context inventory --budget=10 --depth=2
./wl atlas index tag:subsystem-inventory
./wl atlas evidence atlas.subsystem.inventory
./wl atlas graph atlas.boundary.RENDER
./wl atlas gaps
```

The bundled snapshot contains 2,924 records from Worldline 2 at 520513bec.
Offline queries require no JVM or historical checkout. Worldline 3 owns
the proof sources and can regenerate this snapshot with `./wl runtime atlas`. A claim's
status describes its historical evidence. Rerun the appropriate experiment
to make a claim about the current game, loader or mod.

`./wl atlas coverage` lists declared coverage across 28 subsystems. The separate
`./wl coverage` command checks chest criteria. Use `./wl atlas sensitivity DIR`
and its `--gaps` option to read a campaign. Run `./wl sensitivity` to inspect
the 308 recorded interventions. Use `./wl sensitivity extra-rng` for a live
control and candidate with an independent activation check.

## Install private evidence

The repository carries the JVM source and fixtures. Use `./wl runtime sources NEW_FOLDER`
to inspect them. The official and mapped games, mods, compiled historical drivers and
raw recordings stay in private storage. Export the input set to a new directory with
`./wl runtime export PRIVATE_FOLDER` on the prepared machine. On the new machine,
choose a fresh absolute WL_RUNTIME directory and run `./wl runtime install PRIVATE_FOLDER`.
Preserve symlinks. Set JAVA_HOME to JDK 21 and GAME_JDK to the reviewed Java 8 JDK.

```sh
./wl runtime audit
./wl doctor --live
./wl archive
./wl evidence
./wl census
./wl proof protocol preflight
./wl proof server arrow-explosion
./wl proof client basics
```

The registry contains 51 historical receipts across two game versions.
The protocol preflight validates 577 plans without running them. Use
`./wl proof protocol verify` for a live qualification. The runtime guide in
Worldline 3 describes other domains, OpenGL requirements and JDK identities.

For a terrain page, the JVM connects to the official server and C renders the
captured columns. `./wl atlas 777777 1 local/terrain.html --full` draws the
whole area. Omitting `--full` reproduces the older sparse map. The optional
`./wl atlas extensions PROJECT` command loads registered Java extension code.
Run it only on trusted inputs. See `docs/atlas.md` in the Worldline 3 checkout
for the pinned drivers, the external classpath and a list of remaining dependencies.

## Compare two mods

From the same checkout, `./wl routes mango` plans twelve transfers across six
input faces. `./wl routes mango --live --out local/new-mango` requires a prepared
Volume 3 pack and LazuriaLoader. The private output includes local logs, a
record of inputs and report.json. The setup is in the checkout's
`docs/toolchain.md` under “Pipe transfers between mods”.

This experiment compares unpowered macerators and control chests receiving
iron ore from transport pipes. A machine can reject an item identically in solo
and on a dedicated host. Read the outcome alongside the comparison verdict.
The host runs without a guest and keeps the fixture chunks loaded. Client
synchronization and alternative routing systems need their own experiments.

## Install for development

The current workflow uses Linux x64 or WSL with JDK 21. Export the kit from
a Worldline 3 checkout with Capsule C and libjansson-dev available. A local Jansson
installation may be selected with WL_JANSSON. The destination must be new.
The commands below assume the two source checkouts sit next to each other.

```sh
export WORLDLINE_SDK="$HOME/.local/share/worldline/v1"
mkdir -p "$(dirname "$WORLDLINE_SDK")"
./wl doctor
./wl sdk --self
./wl sdk "$WORLDLINE_SDK"
```

If the directory already exists, check its contents first. For a separate
installation, export to a different directory and update WORLDLINE_SDK.
Point PLAYTEST_HOME at the prepared Playtest distribution. The default
installation uses the paths below. Build it from the Worldline 3 checkout
with GAME_JDK pointing to Java 8 and JAVA_HOME to JDK 21.

```sh
./wl runtime build
export PLAYTEST_HOME="${WL_RUNTIME:-$HOME/.local/share/worldline/independent-3}/distribution/playtest"
export PATH="$WORLDLINE_SDK:$PATH"
playtest --version
wl version
```

The local Playtest distribution needs the original
`worldline-test-runner-0.3.1.jar`. The launcher checks the local runner
against the reviewed SHA-256 value
`b48bc1fc3d144f2ea2ea6a9c827d6d12efc3c63e2980b2b741ca49f492d0070b`.
Its source revision and publication policy are separate from the
[documentation snapshot](https://github.com/lazuria-org/LazuriaDocs/blob/e7e24b4244256cb89d25efcc77fe0889de064158/recovered/archive/SOURCES.md). No binary is stored here.

## Pick the entry point

| Where | Command | Question |
| --- | --- | --- |
| Worldline checkout | `./wl check` | Does the offline pilot including the synthetic consumer work? |
| Worldline checkout | `./wl gate` | Do the checks and repository rules hold locally? |
| Consuming project | `playtest test` or `wl playtest test` | Which Java specs pass under this project's configuration? |
| Consuming project | `wl check PRODUCT.jar DRIVER.jar` | Do two fresh JVMs agree with the reviewed observation table? |

The checkout launcher also accepts `playtest` from another working directory.
Use an absolute path to that launcher so the project root stays current.
A normal mod uses the installed commands. The distribution, JDK and input
files determine what can run. A developer does not need a docs checkout to
build a project.

## What a result covers

A local gate can list unresolved portability and timing evidence. Release
checks require the additional evidence. A Java spec with the game disabled
covers its Java observations. A native exact comparison covers its recorded
projection. A headless timing sample cannot establish display latency.

Start with the [first spec](playtest/getting-started.md) or read the
[historical evidence policy](https://github.com/lazuria-org/LazuriaDocs/blob/e7e24b4244256cb89d25efcc77fe0889de064158/recovered/archive/worldline-2/docs/concepts/evidence-policy.md).
