# Worldline 3

Records what the official Minecraft JARs do and judges anything that claims to do the same. In C, from scratch,
with Worldline 2 as its oracle. Early: see [DESIGN.md](DESIGN.md).

```sh
./build.sh                                  # build/wl, needs Clang or GCC on Linux
build/wl verify EVIDENCE TRACES             # every frozen server case against recorded traces
build/wl diff EXPECTED ACTUAL               # the first tick and field where two traces part
```

Tests:

```sh
tests/sha256.sh                             # both hash paths against sha256sum
JAVA_HOME=JDK21 tests/oracle.sh WORLDLINE2 TRACE...   # reports against Worldline 2, on damaged traces
```

Worldline never contains Mojang JARs, assets or decompiled code.
