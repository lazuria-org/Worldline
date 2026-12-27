# Standalone proof runtime

Worldline 3 owns the source, registry and build. The installed SDK remains the
only development dependency of a normal Playtest consumer. No command needs a
checkout of an older Worldline. Keep each player's game, mod archives, mapped
workspaces, generated classes and raw traces private. Never ship this installation.

## What to install

The native commands need the [usual toolchain](toolchain.md). For the JVM
experiments use Linux x64 or WSL, JDK 21 tools, the Java 8 JDK with version
1.8.0_514-b01, Bash, Git, tar, gzip, unzip and an executable /dev/shm. Rendering
also needs EGL and OpenGL development files and a working Mesa driver.
Use WL_GL_PREFIX for a private include and lib/MULTIARCH prefix.

    export JAVA_HOME="$HOME/.local/share/jdk/21"
    export GAME_JDK="$HOME/.local/share/jdk/8"
    export PATH="$JAVA_HOME/bin:$PATH"
    ./wl evidence
    ./wl census
    ./wl sensitivity

These commands read the reviewed registry, the reachability account, protocol
ledger and campaign, respectively. The census includes raw JaCoCo totals only
when both the relevant XML and its pinned hash are available. Raw counts and
the reachability account use different denominators. None of these commands
runs the game. A PIN identifies the recorded claim, not a new verdict.

To build the JVM tools and Playtest without private inputs, use a new location.

    WL_RUNTIME="$HOME/.local/share/worldline/tools-only" ./wl runtime build
    WL_RUNTIME="$HOME/.local/share/worldline/tools-only" ./wl runtime atlas

The default installation is $HOME/.local/share/worldline/independent-3.
Use an absolute WL_RUNTIME to select another one. To transfer a reviewed
installation between private Linux filesystems, run the export on the machine
with the inputs. Restore into a **new** destination on the other machine.

    ./wl runtime export /private/volume/inputs-3
    WL_RUNTIME=/private/new-install ./wl runtime install /private/volume/inputs-3
    export WL_RUNTIME=/private/new-install
    ./wl runtime audit
    ./wl doctor --live
    ./wl archive

Preserve symbolic links. The installer checks the frozen manifest, all 17,015
regular files and the complete relative link list, then rebuilds JVM adapters,
the Playtest 0.3.1 API, runner and provider, and Atlas. A failed installation
does not replace an existing one. Use a new path for a different source receipt.
The private package contains two distinct historical driver builds. The game
profile serves the original server replay and the archive profile serves Java 8
traces and paired runs. Keeping them distinct preserves old observations.
Legacy launcher bytes are part of their receipts. The root command binds
their internal environment slot to the installed game profile and discards
any caller-supplied legacy paths.

## Sources and review

JVM sources live in [the suite oracle](../capsules/suite/oracle/proofs/).
The fixtures archive in [the installer](../capsules/suite/oracle/runtime/)
contains the scenario source trees, contracts, mappings, scripts and evidence
sidecars. Its digest is checked before extraction. To inspect the entire tree
in a new directory without a JDK or the private archive, run

    ./wl runtime sources /tmp/worldline-proof-sources

The individual source manifest covers 7,898 files. The input revisions were
f7035c1f1 for the evidence and recorders, daf189d6e for Playtest and its modules,
and 520513bec for the Atlas importer and data overlay. The importer sorts the
directory traversal before combining references. The OpenGL bridge factors out
identical JNI forwarding code. Generated protocol scenarios remain source code
in the fixture set. No game classes, game source, saves or JARs are in that set.

The historical tool APIs run from locally compiled modules. For example

    ./wl jvm behaviors list
    ./wl jvm trace show /private/example.trace

Use the native commands for current verification. The JVM entry point is for
the historical tool formats including scenario, debug, mapping, fuzz, trace
and pack operations. Subcommands may need their own project, classpath or input.

## Live proof runs

    ./wl proof protocol preflight
    ./wl proof server arrow-explosion
    ./wl proof client basics
    ./wl proof seams sound-above-and-below
    ./wl proof server world-only --game 1.2.5
    ./wl proof wire replay-verify
    ./wl proof realtime check
    ./wl proof render scenes
    ./wl proof render options-verify

For an entire domain, use verify with server, client, lighting, seams, terrain,
census, saves, render, realtime, protocol or wire. A client or server selector
of the form verify-VARIANT uses its historical definition and requires the
matching private artifacts. Protocol preflight builds the 577 plans. Full
qualification starts live JVMs and may take hours. A diagnostic on another JDK
cannot renew a historical seal. Use the domain output to identify exactly
what ran. Some historical campaigns depend on additional local installations.

Each experiment gets a private working copy and an isolated Git index for
protocol input discovery. It cannot replace reviewed answers. In particular,
the server command checks the twins against each other and then hashes the
actual trace against the independent repository sidecar. The archive retains
the original runtime versions including receipts from Java 21.

## Sensitivity

    ./wl sensitivity extra-rng
    ./wl sensitivity proto-b173-extra-rng
    ./wl sensitivity light-order light-pair

The optional case disambiguates repeated names. The Java 21 diagnostic
runs the unmodified mapped control and a candidate separately. A control
must reproduce the frozen observation. C checks startup, installation and
activation independently. An observed change with a witness returns 0.
An exercised but identical observation returns 1. A missing witness,
unrecognized failure or inconsistent control returns 2. The historical
classification is kept separately. A protocol case can legitimately miss
a change detected by a simulation case. The recorded 308 rows are never
silently overwritten by these runs.
