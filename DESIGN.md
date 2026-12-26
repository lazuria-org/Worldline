# Worldline 3

Worldline runs the official Minecraft JARs, records what they do, and judges anything that claims to do the same.
Version 3 is written from scratch in C. Version 2, in Java, is its oracle until version 3 replaces it.

The [development guide](docs/toolchain.md) covers server traces, the original and mapped
drivers, the chest pilot and the criteria catalog. The original transfer projection covers counts. The slots capsule
also tracks which stack occupies each of 68 positions for the wire experiment. Other domains have separate acceptance criteria.

## Where answers come from

```text
  situation ──> simulator (C) ──> suspicion ──┐
      │                                       ├──> queue ──> original game (JVM) ──> kept answer
      └── unexplored ground, random sample ───┘                                          │
                                                       judge <───────────────────────────┘
```

1. **Only the original game says what is right.** It answers once per situation, and the answer is kept with the identity of what gave it.
2. **The simulator explores.** It is the game rewritten in C, cheap enough to try situations in bulk. A difference it finds is a suspicion, never a verdict.
3. **The queue confirms in the background.** Suspicions first, then ground nobody explored, then a random sample of what looked fine. Without the sample, an error shared by the simulator and its judge would stay hidden.
4. **Not judged is not passed.** Every report has three answers.
5. **Nothing is judged twice.** Results are kept by the content of everything they depend on. Failures are never kept.

### Asking the original game

`ask` runs one process of the game per situation, in the order given, so whoever calls it decides what comes first. It uses the
CPUs it is lent and runs behind everything else. What a game says stays in memory. Only the hash of its trace is kept, in a file named by who
answered and what was asked, because traces have 1.5 to 39 MB and hashes are enough to tell that two sides agree. To see
where they part, that one situation is played again.

All 118 frozen server cases were asked this way and gave the frozen hash, in 9.5 minutes on 10 threads. The first attempt used Java 21 and
got 40 of them wrong and 4 unanswered, so the Java that sealed the evidence is part of who answers.

Still missing: asking a kept situation again as part of the random sample, to notice an original that does not repeat itself.
Version 2 plays each case four times for that reason.

Mods stay on the JVM at first: the same situation with mod A, with mod B and with both.

## Everything is a capsule

A capsule is a folder with a contract (`capsule.h`), an implementation and a judge. The implementation can be thrown
away and written again. The contract, the judge and the answers stay. A program is a capsule too, judged from outside.

| Capsule | Owns |
| --- | --- |
| `base` | borrowed text, arenas, how the program refuses |
| `file` | reading a file without copying it |
| `sha256` | the hash, with CPU instructions and without |
| `whole` | whether a trace is complete |
| `sealed` | whether a trace is the frozen one of its script |
| `diff` | the first tick and field where two traces part |
| `wl` | commands and reports |
| `ask` | putting situations to the original game and keeping the answers |
| `java_random` | the random numbers of Java, which decide everything in the game |
| `java_math` | the game's table of sines, and how Java makes a double whole |
| `noise` | the two noises the terrain is made of |
| `climate` | how warm and how wet each column is, and its biome |
| `ground` | stone, water and what covers them |
| `caves` | the tunnels of a chunk |
| `land` | a chunk before anything grows on it |
| `terrain` | the program that says the hash of each chunk of a square |
| `block` | what each block is like |
| `java_set` | the order in which Java walks a set |
| `cells` | the world as blocks see it: cells, light, neighbours, updates put off |
| `day` | what happens in a tick, and in which order |
| `sand`, `flower`, `snow`, `redstone_ore`, `drop` | what those blocks do |
| `play` | plays a situation and says what came of it |
| `tank` | the program that plays situations with every block there is |
| `chamber` | material balance at a settled observation and the experiment adapters |
| `slots` | full stack identity for a chest, player and cursor under left and right clicks |

What a capsule depends on is read from its includes. There is no list to keep up to date.

## What keeps this repository clean

Versions 1 and 2 grew by adding. Version 2 reached 407,000 lines of Java, and its limits on file length were met by
cutting classes into parts. So no rule here is a number of lines. Each one answers to something measured there.
`./capc repo .` checks them all, and the commit hook refuses what it refuses.

| What happened in version 2 | Rule |
| --- | --- |
| 1,312 files and 133,793 lines in one oracle folder: each scenario was a program | `known-files`: every file has a role, and a situation can only be data |
| 13% of the code in blocks repeated in other files | `no-copies`: two functions that differ only in names are one |
| Classes nobody used | `used`: every exported function has a user besides its judge |
| Names such as `m423`, `tail`, `Part2` | `names`: a name says what the thing does |
| Classes cut in pieces to fit a limit | `shape`: every decision must change an answer or save time |
| Anything could reach anything | `one-direction`, `private` |
| Errors swallowed | `system.tsv`: every system function a capsule calls is listed with its reason |
| Pages that described what was gone | `pages`: a page points only to what exists |
| Rules changed together with the code they judged | `rules-apart`: separate commits, and a line that says why |

A capsule's own limits are its records: time, stack and the planted defects its judge does not notice. They were
measured, not chosen, and `capc record` only accepts better ones.

**What the rules do not see:** copied blocks inside different functions, a bad idea that is well judged, and a judge
that is wrong in the same way as the code.

## What version 2 taught us about speed

Case `m1-world` on the official server JAR, one run of 7 seconds on a Ryzen 7 7700, sampling Java code only:

| Where the time goes | Share of samples |
| --- | --- |
| Preparing the terrain before the first tick | 51% |
| Worldline itself: comparing chunks, summaries, text | 41% |
| The game's ticks | 6% |

- Observing from C inside the JVM can remove at most the 41%, which is about 1.7 times faster. It helps, but it does not give scale. The simulator is there for scale.
- Prepared terrain is hard to share. Of 103 cases with the same seed and area, 94 had different terrain, and two cases differed in 198 of 625 chunks at the median. A checkpoint pays when many variations start from one case.
- A full verify of the main suites takes about 1.7 hours, by version 2's own figure. Almost all of it is game processes.

## Principles of the code

- **Memory is lent.** Arenas and mapped files. No allocation hidden inside a function.
- **Fast paths have a base.** Code that uses CPU instructions has a portable version that judges it.
- **Text traces stay as they are.** Their hashes are the evidence.
- **Names of the game are data.** A game version is a table of names and layouts, not a new set of files.

## Order of work

| Step | Done when |
| --- | --- |
| 1. Compare and verify server traces | same report as version 2, every frozen server case verified. **Done** |
| 2. Queue for the original game | a situation goes in and a kept answer comes out; a killed worker changes nothing. **Done for the server** |
| 3. Simulator: terrain | the 625 chunk hashes of `m1-world`. **Before anything grows, done**: each stage answers as the official server does. Missing: what grows, light and the order of loading |
| 4. Simulator: the tick | the same trace as the official server in the 118 frozen cases. **The base is done**: any situation of 25 chunks can be put to both, see [the simulator](docs/simulator.md). Missing: most blocks, everything that moves, inventories |
| 5. First moment of the game: an item in a chest | **Pilot**. The reduced case has both server references. The official client and server also agree across cold restarts |
| 6. Mods: A, B, and both | **Recipe pilot**. Four actual configurations expose a conflict on a fixed workbench input. Automatic discovery of new inputs remains open |
| 7. Client, saves, wire, protocol, rendering | one domain at a time, each judged by version 2 |
| 8. Version 2 retires | both ran side by side on every entry, and no verdict differed |

## Open questions

- How does a prepared world get into a new JVM faster than it is generated?
- Which domains besides the chest pilot should require both official and mapped drivers?
- Which systems are supported besides Linux x64?
- License, and whether the repository is public.
