# Replay against Beta 1.7.3

The game supplies the answer. [The C verifier](../capsules/replay/replay.c) frames the requests,
runs the comparison and reports stable differences. Only the small proof adapters interact
with game objects. This path requires no Java 21 workbench, Rust or Python.

## Run

Install the private runtime and set GAME_JDK as described in the [guide](toolchain.md). Use a local
Beta 1.7.3 server JAR and the pinned Java 8 build. No player saves are involved.

    ./wl replay world --live
    ./wl replay terrain --live
    ./wl replay sand --live
    ./wl replay --all --live

The last command runs all 19 suites in sequence, emits one JSON result per suite
and stops on the first nonzero exit. Run a suite on its own to reproduce a failure.

| Suite | Scope | Rows |
| --- | --- | ---: |
| world | Scripted observations in a 25-chunk test world | 1,224 |
| terrain | Pre-growth chunk digests for a 25 by 25 square and one far coordinate | 626 |
| [Historical suites](../capsules/replay/oracle/history) | Prior cases and reduced examples retained by input and official response digest | 409 |

Use a historical suite name directly. The world driver accepts cells, day, drop, flower,
play, redstone_ore, sand and snow. The stage driver accepts caves, climate, ground, land,
noise, java_math and java_random. The remaining probes are block and java_set.
The last checks the pinned JDK's set behavior. Each suite has its own observation scope.

## Evidence

The initial world suite comes from two new official runs in opposite order. Each digest
also agreed with the earlier recorded official result. Terrain comes from two official
runs. Historical tables preserve the reference half of previously saved cases and echoes.
Only input bytes and digests belong in these tables. The [pins](../capsules/replay/oracle/pins.sha256)
bind the drivers, palettes and data. Review them separately from candidates.

A row is a request, one tab, a lowercase SHA-256 answer digest and LF. A leading @ introduces
hex bytes so even an empty question or an embedded tab can be preserved. Duplicate decoded
questions are invalid. Each driver receives length-prefixed requests (unsigned 32-bit,
little endian). Responses use the same framing with an identity frame first. The two JVMs
process opposite question orders. The launcher checks the JAR and Java build before and
after the run. A full official trace stays in temporary memory.

| Exit | Meaning |
| --- | --- |
| 0 | All responses in this suite were stable and matched the reference |
| 1 | At least one stable answer differed. The report names the first row, starting at 1 |
| 2 | Missing, malformed, inconsistent or unidentified evidence |

Two fresh JVMs test order stability. Cases within a batch share a JVM. For restart and
persistence claims use the session and persistence probes. These results concern vanilla.
A mod or optimization needs a separate candidate run under the same declared inputs.

## World script

The [driver](../capsules/replay/oracle/tank/TankWorld.java) supplies a bounded world spanning
chunks ?2 through 2. Horizontal coordinates run from ?32 to 47 and heights from 0 to 127.
The p, q, m and u commands can probe one coordinate beyond the boundary. A block number
selects an entry in the suite palette. Commands are concatenated with decimal arguments.

| Command | Action |
| --- | --- |
| w seed chance | Initialize the world and its deterministic random sources as the first step |
| y time rains ticks thunders ticks | Set time and weather |
| f x y z dx dy dz block data | Fill the initial box |
| l | Initialize light |
| p x y z block data | Place a block and notify neighbors |
| q x y z block | Replace the block while keeping its data |
| m x y z data | Change metadata |
| u x y z | Use the selected block |
| a x y z | Place one of up to four stationary player markers |
| t count | Advance up to 199 ticks |

Each l, p, q, m, u and tick records a checkpoint. The driver records random state,
new entities, up to 64 changed cells and summaries of the changed cells and light.
The projection limits what a match establishes.
