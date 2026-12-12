# Original road acquisition and path selection

`mw_original_road_walk` is the recovered `road_walker::walk_road800206F8`
provider for `mw_original_ai_roads_update`. It uses the original static road
grid, candidate projection, graph traversal and endpoint scoring. It does not
replace road acquisition with a nearest-segment or generated-waypoint policy.

The provider queries the original grid with the source fixed radius25, reads
the original packed cell road references and deduplicates/sorts candidate
segment IDs. Racing admission uses the actual segment flag0x8000. Each candidate
is initialized through the recovered `WRoadNav::InitAtSegment80301D8C`, with
constructor defaults, path0, lane3 and navigation2. Original one-way reversal
and selectable-lane snapping precede candidate cost calculation.

Start records retain the original32-byte semantic layout. The source STLport
introsort/final insertion sort is reproduced, including threshold16, median
selection, equal-cost partition swaps and heap fallback. A segment-number tie
breaker would change the original selection and is not added.

`walk_all_paths800212C8` follows attached directional segments, then visits the
original junction's segment array in order. It retains source one-way, racing
and restricted-road admission, remaining near/far distances, inherited penalty,
and source walk/end counters. `evaluate_end80021620` constructs the actual two
targeted `path_spot` navigations, applies the original directional and previous
segment penalties, and publishes the selected current/near/far spots only when
the full search succeeds. The original source bounds stop new branch traversal
after more than31walk entries or9endpoint evaluations. Malformed zero-length or
cyclic road records additionally reject execution rather than spin indefinitely.

## Runtime storage and failure behavior

The production callback uses caller-owned reusable storage: a seen bitset for
the network's segment count, a candidate-record array and an aligned workspace
queried by `mw_original_road_walker_workspace_bytes/alignment`. Its workspace
holds current search state, temporary navigations/cookies, grid-cell IDs and a
shared child block for the projection and path-spot `_work` APIs. There is no
per-query allocation. Insufficient candidate capacity rejects the complete
search rather than dropping candidates.

The standalone candidate convenience API allocates temporary workspace for
host tooling; production and nested consumers use `_candidates_work` or the
configured full callback. The workspace cannot overlap input vectors, scratch
records or published outputs. Scratch bytes and sort order are temporary and
may change on failure; the output spots and `found` value remain unchanged on
rejection. A successful search with no result sets `found=false` while retaining
the caller's previous spots. Workspaces are reused serially, never concurrently.

## Verification

`tools/road_walker_reference.py` executes the unchanged original STL sort,
graph traversal, targeted path-spot initialization and endpoint scoring from
explicit projected candidate records. The256-case run had zero mismatches:
217found results,39not-found results,128introsort-partition cases (including
equal-cost records),3398walk entries and1382endpoint evaluations. Private report:
`/workspace/port-research/race-ai/road-walker-verification.json`.

With `--grid`, the same tool additionally runs the entire original
`walk_road800206F8`, including the original grid lookup, set insertion,
candidate projection, sort and selection against unchanged Rockport arrays.
Allocator/spline memory ownership and profiler-only clock calls are explicit
reference boundaries. Numeric projection, navigation and selected path spots
are not supplied by callbacks. Each full call has isolated original manager
state so artificial allocator-address reuse cannot corrupt source global lists.
The final32whole-function calls passed with zero output differences, including
16found and16not-found results. The final full-call report is
`/workspace/port-research/race-ai/road-walker-full-verification.json`.

The ASan/UBSan fixture executes32native queries against the actual original
grid and network, checks meaningful selected spots, and rejects undersized,
misaligned, overlapping or missing workspace/scratch and null/nonfinite input without changing
published outputs.

## Remaining ownership

The caller still constructs the actual AI owner, configures matching original
grid/network assets, supplies source strategy/avoidance/desired-speed inputs,
and includes owner navigation and physics in the enclosing vehicle transaction.
This provider removes the synthetic road-acquisition callback gap; it does not
itself activate main opponents or establish complete GameCube driving trajectories.

The immutable exported network has6538segments and **zero** flags0x8000. Original
racing acquisition consequently rejects those raw candidates; its source-exact
not-found result must not be bypassed. The actual race-path/road activation
producer must supply the original dynamically classified flags before racing
owners can acquire roads. Non-racing acquisition works on the raw source grid.
