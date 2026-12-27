# Original game and loader measurements

Run the official game and the same game with the pinned Lazuli Loader in fresh
headless JVMs. Use the prepared Worldline 2 checkout named by WORLDLINE2_EVIDENCE.
Keep its artifacts, compiled drivers and local inputs unchanged until the run ends.
The client needs the existing clientstep runner, launcher, official and headless
classes. The server needs the gate classes and one prepared lockstep build.
Both need JAVA_HOME for JDK 21. Set GAME_JDK to the pinned JDK 8 for the server.

    ./wl baseline client --live local/client-run 4
    ./wl baseline server --live local/server-run 2
    ./wl baseline client --live local/client-sample 1 basics
    ./wl baseline server --live local/server-sample 1 arrow-explosion

Use a new directory for every run. An optional worker count from 1 to 8 defaults
to 1. The optional final name selects a single case. Use parallel batches for
fidelity. For timing, run one worker on a quiet machine with a fixed CPU set.
Repeat the experiment in separate folders. Keep any changes to machine load
with the observations.

## A loader built elsewhere

Set WL_LOADER to a loader's archive for the chosen side and B runs it in place of
the pinned one. The pinned evidence stays as it is: the run makes a view of it in
its scratch folder that names the other file, and the profile records its digest.

    WL_LOADER=../LazuriaLoader/target/loader/dist/lazuria-loader-b1.7.3-client-0.1.0.jar \
      WL_LOADER_HAZARDS=../LazuriaLoader/src/playtest/resources/original/hazards.tsv \
      ./wl baseline client --live local/today 4

WL_LOADER_HAZARDS lists the calls of that loader whose order the driver cannot see
is fixed, one a line: the text of the refusal after "PIN: ", a tab and the reason.
The loader's project reviews it. WL_LOADER_HOOKS names the class the server driver
fires its hook sites through, lazuria.core.Hooks unless set. A failed run leaves
its logs in the output directory's failed folder.

## Evidence

The [client list](../capsules/paired/oracle/client.tsv) and
[server list](../capsules/paired/oracle/server.tsv) contain loader case names,
vanilla script stems and script digests. Both sides get a private copy of the
same verified input. The loader PIN, game identity checks, prepared class files,
launcher, compiler output, JDK identities, machine and runtime flags travel with
each batch through its profile and identity files. The launcher snapshots the adapter files in RAM and checks the driver
identity again after all children exit. Keep the whole directory together.
This is local experimental evidence. The historical inventory and freeze
receipts keep their original meanings.

The [paired command](../capsules/paired/capsule.h) schedules original, loader,
loader, original. A and B each receive two independent launches. The server
uses the canonical JDK 8 on both sides. The client uses the same harness JDK 21
on both sides because the Knot driver requires it. A new JDK 21 comparison
does not certify Java 8 compatibility. The client records headless observations.
Screen pixels, GPU behavior, arbitrary mods and active optimization hooks are
outside these claims.

Each JSON row contains the input and two trace digests, then elapsed microseconds
and peak child RSS in KiB in launch order. Each trace must name its input and
end with the correct line count. The observations on each side must be repeatable.
A stable disagreement returns 1. A missing input, broken trace, failed launch or
unstable side returns 2. A complete match returns 0. Check the summary and exit
status before using any timing. A failed case keeps its available raw traces
under the output directory. No comparison replaces frozen answers.

## Timing scope

Elapsed time includes process and JVM startup, launcher work, fresh game
initialization, the script, trace output and shutdown. The preparatory build
and the C comparison are outside the timer. The two launch paths differ,
including class remapping and proof instrumentation. Peak RSS is the largest
observed process in the child tree, not the sum of simultaneous memory use.
For ABBA samples, compare positions 1 and 4 with 2 and 3. Report ranges as well
as a central value. This protocol cannot establish frame rate or steady-state
tick latency. Profile those inside the JVM before choosing an optimization.

## Bounded checks

Each proof declares its input domain in the capsule's prove.c. A passing proof
covers that model only. In particular, host behavior, full game semantics and
unbounded input sizes remain outside the models.

| Capsule | Property or scope |
| --- | --- |
| ask | Last complete log line for up to 16 input bytes |
| base | Small byte slices and arena growth up to 64 bytes |
| chamber | Decimal counts up to 12 input bytes |
| diff | First token split up to 16 bytes |
| file | Mapping range and status under a POSIX model up to 4096 bytes |
| paired | Client framing for prefixes up to 96 bytes |
| questions | Length-prefixed views in buffers up to 64 bytes, including empty payloads |
| replay | Nonempty answer frames in buffers up to 64 bytes |
| sealed | Receipt lengths through 64 for one fixed minimal server trace |
| sha256 | Portable known-answer check for the single input abc |
| slots | Slot and cursor totals, stack limits, kind and metadata for either button |
| whole | Server framing for prefixes up to 98 bytes |
| wl | Selection of .script directory entries through 16 bytes |

Performance checks for base, file and sealed time a batch of 512 aligned
allocations with writes, one warm read-only mapping and release of the RAM-hosted runner, and one pass
through the seal judge's case table respectively. A command-line program has
no in-process timing workload in Capsule C. Its missing record remains open.
