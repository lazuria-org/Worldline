# Atlas and the Worldline 2 boundary

Use Atlas to locate an experiment before writing a new one. A record carries its
original status, evidence names and links. An entry can be unknown or rejected.
Finding a claim does not rerun its proof or establish the behavior of a new mod.

## Local knowledge queries

The following queries use the reviewed snapshot in this checkout. They need the
native CLI prerequisites, with no JDK, original game or Worldline 2 checkout.

    ./wl atlas status
    ./wl atlas search chest
    ./wl atlas index tag:subsystem-inventory
    ./wl atlas context inventory --budget=10 --depth=2
    ./wl atlas context redstone --json
    ./wl atlas show atlas.role.ADD_VERTEX
    ./wl atlas graph atlas.boundary.RENDER
    ./wl atlas evidence atlas.subsystem.inventory
    ./wl atlas taxonomy
    ./wl atlas tags
    ./wl atlas changed --since M350
    ./wl atlas coverage
    ./wl atlas gaps
    ./wl atlas export

Search matches substrings. Index ranks up to 50 records. Context combines lexical
matches with incoming and outgoing evidence links, sorted by score then ID for
direct hits. Set a record budget from 1 to 1,000 and a depth from 0 to 3.
The default is 64 records at depth 1. Depth 0 limits direct results to 100.
For compatibility, JSON follows a one-line command marker. Graph also reports
reads, writes and dependencies from the role catalog.

Coverage displays 196 declared units across 28 subsystems and seven dimensions.
The 197 entries in gaps are research leads. Neither value is a JaCoCo branch
count. Use `./wl coverage` for the separate chest experiment.

## JVM boundaries

    ./wl atlas 777777 1 local/legacy.html
    ./wl atlas 777777 1 local/full.html --full
    ./wl atlas extensions /path/to/trusted/project

Use the reviewed game JDK 8, JDK 21 tools and the prepared WORLDLINE2_EVIDENCE
checkout. Alternatively set WL_ATLAS_DRIVERS to a private directory containing
`worldline-api-1.463.0.jar` and `worldline-provider-b173-server-lifecycle-1.463.0.jar`,
and WL_ATLAS_SERVER to the official Beta server JAR. The adapter and game hashes
are checked by [the native driver](../capsules/chamber/oracle/native/atlas_live.h).

The seed probe connects to a temporary official server. C validates the returned
chunk coordinates and builds an HTML page at a new path. Radius is 1 through 4.
The original renderer advances X by 16 and Z by 1. For radius 1 this gives 144
cells in a 48 by 48 area. Use `--full` to draw all 2,304 columns. For seed 777777,
radius 1, the compatibility page matched the original Java renderer byte for byte.
This page is a top-block visualization, separate from client rendering tests.

For a project with legacy `worldline/extensions` manifests, set WL_ATLAS_EXTENSION_CP
to the trusted compiled extension classpath. Discovery runs the extension's Java
entry point. The C importer combines its observational pages with the reviewed
store in memory and reports the combined digest. No change is written to the store.
The example.sdk-fixture comparison matched eight contributions and the combined hash.
New Playtest projects keep their normal `src/playtest` layout.

## Snapshot and verification

The [data](../capsules/chamber/oracle/atlas/data.atlas) is the canonical Atlas export
from Worldline 2 commit `520513bec1473e33c07f54efefe682f0e7a95f69` using CLI 1.463.0.
The CLI archive digest was `caadd0b6f72f6eb900d36dd455eff8e6354d92c11c5bbfdddaf884dd2025fd5b`.
The 2,924 records include 675 experiments, 231 scenarios and 1,320 claims.
The export contains 1,544 verified records across all categories. Historical links
resolve against that research checkout. They do not embed traces, JARs or source trees.

To audit a replacement, run the original `worldline atlas export` at the intended
research revision. Keep the two-line receipt separately. Compare the remaining
bytes with data.atlas and the declared digest. Review added, removed and changed IDs,
their evidence and links. The prepared Java 8 evidence checkout at `f7035c1f1`
also exported 2,924 records, with 53 different evidence fields and 46 different
reference lists. Its digest starts with `94f2694f`. The reviewed main export
starts with `f3e146a4`. Never combine entries based on record count alone.

The [catalog](../capsules/chamber/oracle/atlas/catalog.tsv) contains the 352 role
names, reads, writes and dependencies from SemanticCatalog.standard().mappings(),
ordered by role, with comma-separated values and a dash for an empty field.
These edges are absent from the canonical record export. Verify both pinned files
and the [28 command transcripts](../capsules/chamber/oracle/atlas/answers.tsv)
against the old implementation before reviewing a new snapshot. The table stores
a SHA-256 of stdout and the arguments following `atlas`. The offline gate checks
each transcript, input rejection and malformed reports.

## What still lives in Worldline 2

| Area | Available in Worldline 3 | Still needed for parity |
| --- | --- | --- |
| Knowledge | Local Atlas, graph, context, extensions, seed maps | Regenerating the store from the functional census, semantic catalog, mappings and original research |
| Evidence | `archive` verifies 118 server and 136 client traces in the reviewed Java 8 archive | Standalone historical artifacts, JDK-specific receipts, full dual-twin recording and resealing |
| Loader | `baseline` supports 35 client and 19 server cases, including an external loader | The prepared clientstep and lockstep builds and full historical variant matrix |
| Playtest | Native launcher, compiler cache, batches, projections and SDK | Existing JVM runner 0.3.1, its packaging and upstream test APIs |
| World | 19 replay suites including 1,224 world Moments and 626 terrain questions | Complete historical worldgen, lighting, save schema and client-seam campaigns |
| Network | Loopback wire session, restart and chest tests | All 577 protocol scenarios and the complete wire transcripts including two-client sessions |
| Rendering and timing | Headless scenarios, terrain view, profiler and paired runs | Frame oracle, options round-trip and original realtime tolerance bands |
| Coverage | Atlas coverage, local criteria, mutation controls, `atlas sensitivity DIR [--gaps]` reads campaign reports | Full JaCoCo branch account, reachability census and JVM sensitivity campaigns with independent activation witnesses |
| Tools | Case generation, replay, profiling, reduction for selected paths | Full historical fuzz, debug, trace UI, semantic mapping and pack tooling |
| Versions | Beta 1.7.3 | 1.2.5 and cross-era analysis remain separate research |

`./wl inventory` indexes selected file layouts. A zero can mean the domain uses
another format. Keep both research and evidence checkouts until the corresponding
recorders, rebuilds and replay comparisons work independently. Scope new parity
work to Beta 1.7.3 before considering another game version.
