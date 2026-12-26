# The simulator

The game rewritten in C, one capsule for each thing it knows how to do. It exists to try situations in bulk. The official
server says what is right, and it is asked about the same situations.

## How the pieces fit

| Capsule | What it is |
| --- | --- |
| `block` | what each block is like: a table, checked against the server's |
| `cells` | the world as blocks see it: cells, light, who is told of a change, updates put off for later |
| `day` | the order of things in a tick: weather, night, updates, what chance picks near players |
| `sand`, `flower`, `snow`, `redstone_ore` | what some blocks do. Each one fills entries of `does` in a world |
| `drop` | an item that leaves a broken block |
| `play` | plays a situation written as text and says what came of it |
| `tank` | the program that does it from a command line, with every block there is |

A block never calls another block. It changes cells, and `cells` tells the neighbours. Things that move are announced
through `arrives`, and whoever runs the world decides what to do with them.

## The tank

`capsules/play/oracle` runs the official server's own `World`, from the untouched JAR, over 25 chunks in memory. No
network, no files, no threads. It answers hundreds of situations in about a second. Generators that the game
seeds from the clock get a seed as their classes load, as the lockstep traces do.

A situation is a text that both sides read the same way. `capsules/play/capsule.h` has its grammar. The blocks it may
use are the `PALETTE` of the judge, so a capsule is only asked about blocks it knows, and `block:kinds` says how many
values of its data make sense.

The answer has the state of `World.rand` and `Math.random`, the updates that wait, the cells that changed, and sums of the
changes and of the light, after every tick. One draw too many shows at once.

## Adding what a block does

In what follows `capsules/flower` stands for the new one.

1. Read the block in the deobfuscated source of version 2's local workspace. Never copy or commit that source.
2. Write a folder like `capsules/flower`: a contract with one function that teaches a world its blocks, the code, a
   judge with a `PALETTE` and `PLAY_JUDGE`, and `oracle/ask.sh`.
3. Draw situations and look for differences:
   `python3 capsules/play/oracle/situations.py capsules/flower 200 1 FOLDER`, then `./capc moment capsules/flower FOLDER/*`.
   When one differs, cut it down and compare the text of `tank` with the text of the server.
4. Write by hand the situations that chance does not reach, one per file in a folder outside the repository. Then
   `capsules/play/oracle/cover.sh flower FOLDER 300 1` draws more, adds the fewest that show decisions of your code nothing
   showed yet, and keeps them all with the official answers. Keep them short and few: every check plays them all.
5. `./capc check`, `./capc shape`, then `./capc echo capsules/flower --seconds 20`, then `./capc record` on an idle machine.
   `shape` names each decision that changes no answer: remove it, or write the situation that shows it matters.
6. Teach it to `tank` and to the palette of `play`.

When the tank cannot ask what a front needs, extend the grammar on both sides in the same commit: `capsules/play/play.c` and
`capsules/play/oracle/TankWorld.java`. A new letter changes no old answer.
