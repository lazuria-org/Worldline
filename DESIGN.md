# Worldline 3

Worldline runs the official Minecraft JARs, records what they do, and judges anything that claims to do the
same. Version 3 is a new implementation in C, designed from what version 2 measured. Version 2 is its oracle.

Status: the first modules (`diff`, `whole`) work. The rest of this page is the plan, and is older than two decisions that
still have to be worked into it: everything is a capsule, and there will be a simulator of the game in C. The original
game answers once per situation, answers are kept, the simulator only raises suspicions, and the JVM confirms them.

## What version 2 taught us

Measured on a Ryzen 7 7700, on 2026-12-26, with the case `m1-world` on the official server JAR (7 seconds, one run, sampling Java code only):

| Where the time goes | Share of samples |
| --- | --- |
| Preparing the terrain before the first tick | 51% |
| Worldline itself: comparing chunks, summaries, text | 41% |
| The game's ticks, the part we came for | 6% |

- A full verify of the main suites takes about 1.7 hours and 4 CPU-hours (version 2's own figure). Almost all of it is game processes, not the tools around them.
- 100 of 105 server cases prepare a 196-block area around the spawn, and all 105 use only 8 world seeds. Sharing the world seed is not enough to share the prepared world. Of 103 cases with the same world seed, area and 625 chunks (newer checkout, 118 cases), 94 had different prepared terrain, and two cases differed in 198 chunks at the median. Most chunks have 2 to 5 versions. A checkpoint therefore pays when many variations start from **one** case, not across the cases that exist.
- Version 2 is 407,000 lines of Java. Each game version has two drivers (official and mapped names) that repeat the same calls.

Rewriting only the tools would make a small part faster. The gain is in how the game is run and observed.

## Principles

1. **Version 2 is the oracle until version 3 replaces it.** A module is done when it gives the same bytes and the same verdicts, on real evidence and on damaged evidence.
2. **The official JARs are still the only truth.** Version 3 never becomes evidence for itself.
3. **One observer.** The same C code reads the official game and a candidate. Today each side writes its own trace, so each side can be wrong in its own way.
4. **Names are data.** A game version is a table of names and layouts, not a new set of classes.
5. **Nothing is judged twice.** Results are kept by the content of everything they depend on. Failures are never kept.
6. **Not judged is not passed.** Every report has three answers.
7. **Memory is lent.** Arenas and mapped files, no hidden allocation. See `src/base.h`.
8. **Fast paths have a base.** Every use of CPU instructions has a portable version that judges it.

## Architecture

```text
  official JVM ── agent (C, JVMTI) ──┐
                                     ├── observer ── events ── codec ── store
  candidate ── state interface ──────┘                 │
                                                       └── judge ── report
  supervisor: queue, workers, slots, time limits, one timing at a time
```

| Module | Owns | Knows nothing about |
| --- | --- | --- |
| `base` | slices, arenas, mapped files | everything else |
| `sha256`, later other kernels | one pure function each, as Capsule C capsules | files, games |
| `trace` | the text format, whole or broken, where two traces part | how a trace was made |
| `store` | evidence, PINs, results by content | what the evidence means |
| `observe` | from game state to events: changed cells, entities, digests | whose state it is |
| `agent` | loading into the official JVM, seeding randomness, calling the game | the format of a trace |
| `run` | processes, queue, limits, replacing the dead | domains |
| `wl` | commands and reports | how anything is done |

A module depends only on the ones above it. A domain (server, client, terrain, saves, wire) is a table of names,
inputs and observations over these modules, not a program of its own.

### The agent

The JVM loads native agents. One in C can rewrite classes as they load, call the game by name and read its
arrays without copying them to Java objects. It would replace the Java agent, the drivers and the observer.
This is the largest bet of the design and comes with a test: `m1-world`, same hash, less time.

### The state interface

A candidate exposes its state (chunks, entities, scheduled ticks, random states) through a small C header, or
through shared memory when it runs in another process. It no longer has to reproduce Worldline's text. Candidates
that already write traces keep working.

### The format

Text traces stay as they are: their hashes are the evidence. Inside, events are binary and the text is
generated from them, so the frozen hashes still judge every step.

## Order of work

Each step ends with something version 2 can judge.

| Step | Done when |
| --- | --- |
| 1. `trace`: verify and compare | same report as version 2 on thousands of damaged pairs; every frozen case verified. **Done for the server domain** |
| 2. `store`: manifest and PINs | same answer as version 2 on all 51 entries, and on altered copies |
| 3. `agent` and `observe`, server domain | every frozen server case has the frozen hash, in less time |
| 4. Reusing prepared worlds | the same hashes with preparation skipped, or a written reason why it cannot be |
| 5. `run` | the server suite in one command; a killed worker changes nothing |
| 6. State interface, with a first candidate | a planted error is found at its exact tick and field |
| 7. Client, terrain, saves, wire, protocol, rendering | as step 3, one domain at a time |
| 8. Version 2 retires | both ran side by side on every entry, and no verdict differed |

## Open questions

- Can a prepared world be restored into a new JVM faster than it is generated? CRIU, CRaC and restoring the game's own state from the agent are the candidates.
- Does version 3 keep the mapped twin? It exists to catch errors of the driver. One observer and one table of names may need another safeguard.
- Which systems are supported besides Linux x64?
- License, and whether the repository is public.
