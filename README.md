# Worldline 3

Records what the official Minecraft JARs do and judges anything that claims to do the same. In C, from scratch,
with Worldline 2 as its oracle. Early: [DESIGN.md](DESIGN.md) says what works and what is a plan.

```sh
./capc build capsules/wl build/wl     # the program
build/wl verify EVIDENCE TRACES       # every frozen server case against recorded traces
build/wl diff EXPECTED ACTUAL         # the first tick and field where two traces part

./capc build capsules/ask build/ask
build/ask capsules/ask/oracle/server-b1.7.3.sh KEPT SITUATION...   # what the official server answers, kept in KEPT
```

## Changing it

Code is judged by Capsule C, expected beside this folder or at `CAPSULE_C`. It runs on Linux x64, WSL included.

```sh
./capc watch capsules/diff            # while you write: judged on every save
./capc repo .                         # everything, as a commit is judged
git config core.hooksPath .githooks   # once: refuses a commit that does not pass
```

Only `NAME.c` is free to change. A judge or a contract changes in its own commit, with a line `Judge: why`.
To add something, start with its contract and its judge. If it is a situation and not a behavior, it is data: it goes to
`cases.bin` or is found by `./capc echo`.

The oracle needs `WORLDLINE2`, a built checkout of version 2, and `JAVA_HOME`, a JDK 21. Everything else runs without Java.
The official server needs `WORLDLINE2` too, and `GAME_JDK`, the Java 8 its evidence was sealed with.
Use `./capc echo capsules/diff --audit` to recheck every answer. See [the comparator evidence](docs/diff-evidence.md)
for the difference between an independent evaluation and a targeted regression test.

Worldline never contains Mojang JARs, assets or decompiled code.
