---
publish: true
title: Run your first Playtest spec
description: Verify your setup on the block ID registry and inspect a deliberate failure.
status: stable
since: 0.3.1
---

# Run your first Playtest spec

This exercise uses the registry supplied by the test API. It runs with the
game disabled. Begin with the [installed kit](../overview.md)
and an empty directory.

## Choose the runtime

Create `playtest.toml` at the project root.

```toml
game = "b1.7.3"

[runtime]
enabled = false

[report]
reporters = ["default", "json", "junit"]
```

## Write the spec

Save this class as `src/playtest/java/example/GlassSpec.java`.

```java
package example;

import org.lazuria.playtest.PlaytestSpec;
import org.lazuria.playtest.vanilla.Blocks;
import static org.lazuria.playtest.Expect.expect;
import static org.lazuria.playtest.Playtest.test;

public final class GlassSpec extends PlaytestSpec {
    @Override protected void define() {
        test("glass has legacy ID 20", () -> expect(Blocks.GLASS.legacyId()).toEqual(20));
    }
}
```

## Run, break and restore

Run `playtest test` from the directory containing the TOML file. The runner
discovers one spec, reports one passed test and returns 0. Open
`build/playtest/report.html`. The JSON and JUnit reports sit next to it.

Change only `.toEqual(20)` to `.toEqual(21)` and run the command again.
One test must fail and the command must exit 1. Inspect the expected and
received values in the report. Restore 20 and rerun. The documentation check
runs these steps in a temporary project.

For a library JAR, add a top-level `classpath = ["build/aero.jar"]` before
the TOML sections and build the library before running the spec. See the
[Aero example](https://github.com/lazuria-org/Aero/blob/main/docs/animation.md). Enabling a game-backed runtime is a
separate operation with its own artifacts and proof requirements.

See also [project layout](project-layout.md) and [version differences](status.md).
