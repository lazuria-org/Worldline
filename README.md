# Worldline 3

Start with the [b1.7.3 development guide](docs/toolchain.md). Worldline owns the game
experiments, evidence and project guidance. Capsule C supplies the reusable tools.
Use Linux or WSL with JDK 21. Place Capsule C alongside this repository or set CAPSULE_C.

    ./wl doctor
    ./wl skills
    ./wl plan
    ./wl check
    ./wl simulate
    ./wl compose --all
    ./wl compose --calibrate
    ./wl compose --suggest --auto climate ground caves land terrain
    ./wl compose --moments --auto day snow --plan
    ./wl compose --moments --auto flower sand --live
    ./wl compose --graph world --plan
    ./wl compose --graph terrain --all
    ./wl session
    ./wl coverage
    ./wl mods --calibrate
    ./wl echo --plant
    ./wl gate

The [design](DESIGN.md) tracks other domains. Existing trace and queue commands are available
from the same launcher. Use the positional arguments of the original programs.

    ./wl verify EVIDENCE TRACES
    ./wl diff EXPECTED ACTUAL
    ./wl ask KEPT SITUATION...

## Changing it

Set `JAVA_HOME` or put the JDK on `PATH`. Native commands like `fast` and `watch` start Capsule C directly.

```sh
./wl watch capsules/diff            # while you write: judged on every save
./wl gate                            # pilot plus repository check
git config core.hooksPath .githooks   # once: refuses a commit that does not pass
```

Only `NAME.c` is free to change. A judge or a contract changes in its own commit, with a line `Judge: why`.
To add something, start with its contract and its judge. If it is a situation and not a behavior, it is data: it goes to
`cases.bin` or is found by `./wl raw-echo`.

Live checks use local game archives only. The comparator needs `WORLDLINE2`, a built checkout of version 2, and `JAVA_HOME`, a JDK 21. The workbench needs JDK 21 for offline checks too. Only live runs launch the game.
Use `./wl archive` with `WORLDLINE2_EVIDENCE` pointing to the reviewed Java 8 evidence checkout. The guide lists the local paths.
The official server needs `WORLDLINE2` too, and `GAME_JDK`, the Java 8 its evidence was sealed with.
Use `./wl raw-echo capsules/diff --audit` to recheck every answer. See [the comparator evidence](docs/diff-evidence.md)
for the difference between an independent evaluation and a targeted regression test.

Worldline never contains Mojang JARs, assets or decompiled code.
