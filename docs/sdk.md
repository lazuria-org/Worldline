# Worldline consumer kit v1

A project owns its code, its test adapter, its Moments and its reviewed answers.
Worldline owns the recording protocol, repeated execution and the verdict. The
dependency points from the consumer's development build to an installed kit.
The product runs without the kit. The offline Worldline gate needs no consumer.

## Export once

Use Linux x64 or WSL, the Worldline checkout, Capsule C and JDK 21 to build it.
Choose a new directory. The exporter refuses to replace an existing kit.

    mkdir -p "$HOME/.local/share/worldline"
    ./wl sdk "$HOME/.local/share/worldline/v1"
    ./wl sdk --self

The resulting directory contains the `wl` launcher, native `suite` judge,
`probe.jar` and a checksum manifest. Copy the directory as a unit. Development
checks run with Bash, coreutils, a Linux x64 JDK and executable /dev/shm.
They require no compiler for C, neighboring repositories, server or network.
The probe API targets Java 8. Set JAVA_HOME to the JDK used to run the product.

Both `./wl check` and `./wl gate` exercise the relocated kit with a synthetic
consumer in a clean environment. The self-test builds a product without the
probe API, then a separate driver. A deliberate product mutation must fail.
A probe loaded from the product, a different projection, extra reference rows
and a missing driver must all stay unresolved. Keep concrete consumer scenarios
in their own repositories. Historical paired experiments can still select
external artifacts and reviewed receipts explicitly.

## In a consuming project

1. Compile the product as usual. Keep its runtime classpath independent of the kit.
2. Compile a public class named `WorldlineProbe` in the default package into a
   separate driver JAR. Provide a public no-argument constructor and implement
   [worldline.Probe](../capsules/suite/oracle/Probe.java) with the product and
   `probe.jar` on the development classpath. Return a versioned projection
   name and one printable ASCII result for each input.
3. Run the installed CLI in the project root. The two arguments are trusted local
   Java artifacts. The test executes their code with the caller's permissions.

    "$WORLDLINE_SDK/wl" version
    "$WORLDLINE_SDK/wl" check build/product.jar build/driver.jar

The command reads two files in `worldline/`. Use literal tabs between columns
and LF after every line. The first line in `moments.tsv` has three columns,
`worldline-v1`, `b1.7.3` and the projection name. Each following row contains
an ID and its input. In `expected.tsv`, the first line is `script ` followed by
the lowercase SHA-256 of the complete Moments file. Follow it with the same IDs
and their independently reviewed results. Never derive answers from the candidate.

At least one row is required. Use one to 64 lowercase letters, digits or hyphens
for names and IDs. IDs must increase in byte order. Inputs and observations
are nonempty printable ASCII fields. A whole row is limited to 4096 bytes
excluding LF. Change the projection name if its semantics change.

Two fresh JVMs each run one probe instance over all rows in order, with a
30-second timeout per process. A probe receives only the input field. Keep
observations deterministic and reset any scenario state as needed. The kit
records hashes of the JDK, artifacts, checks, inputs and both traces. Capture
stdout and the exit status together. Checksums detect drift, not authorship.
Run trusted code only. The working directories provide no security isolation.

| Exit | Interpretation |
| --- | --- |
| 0 | Every row agrees with the reviewed reference in both recordings |
| 1 | Both complete recordings agree and disagree with the reference at a named case |
| 2 | The experiment is incomplete, unstable, malformed or incompatible |

The kit compares exact projections. A passing value check alone establishes
neither game fidelity, graphical equivalence nor performance. Live game drivers,
distributions and search remain separate capabilities in the main CLI.
