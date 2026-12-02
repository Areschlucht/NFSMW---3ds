# Original candidate-road projection

`mw_original_road_project_segment` implements the actual candidate-specific
`WRoadNav::InitAtSegment80301D8C` path used by `road_walker::walk_road`. It takes
an original candidate segment, actual world position and direction, and the
configured destination navigation. It does not choose a nearest segment or
replace the original search/scoring policy.

The original path first calls `GetSegmentPointIntersect802FA734`, including the
repeated normalization and separate projected-distance operations in
`GetLinePointIntersect802FA7D0`. Curved segments evaluate the original raw road
spline, then run `FindClosestOnSpline80300764` with world-distance steps1 and.25
in that order. Each pass derives its parameter step from the original encoded
segment length, chooses the source sign, and accepts an equal or shorter
distance until the source stopping condition. There is no fitted analytic or
iterative substitute for this source stepping.

The second `InitAtSegment80301B6C` chooses orientation from the actual direction
or active source race-filter direction bit, initializes bounds, controls and
geometry, then calls the non-traffic `InitLaneOffset803013E0` path unless the
source `keep_centre` argument is true. That path uses the original normalized
geometry tangent and XZ cross operation before rebuilding the lane geometry.
The source cookie trail is reset after all of these operations.

The implementation supports navigation types0,2,3. Traffic type1 has a separate
paired-lane selection branch inside `InitLaneOffset` and is explicitly rejected;
the actual road-walker temporary navigation is type2. `FindClosestSegmentInd`
is a different grid-search operation and is not silently implemented by this
candidate-specific API.

`mw_original_road_project_reverse` implements `Reverse802FC1C0`, including its
race-filter/global/IsOnRacePath admission condition for path types2/4. The
global and path predicate are explicit actual owner observations. The default
ownerless road-walker temporary navigation has its race filter false. Position,
parameter, orientation, bounds/controls/splines and cookie history follow the
existing recovered native geometry stages. The snap wrapper supplies the actual
segment/node/profile context to the recovered original lane snap consumer.

Navigation and cookies publish together after success. Invalid inputs, a
malformed candidate/profile or a late cookie reset failure leave both outputs
unchanged. A bounded non-progress/iteration refusal protects malformed road
data without changing any accepted original-road stepping result.

## Verification

`road_nav_projection_reference.py` executes the complete unchanged original
candidate InitAtSegment and Reverse, their original raw projection and spline
refinement, bound/control generation, lateral setup, evaluation and trail reset
against unchanged Rockport nodes, segments and lane profiles. The lazy cached
spline's allocation/list-head is an explicit reference memory boundary; no
numeric projection, spline position or orientation result is supplied by hooks.
The source Reverse global and IsOnRacePath getter are explicit owner inputs.

The source comparison passed512candidate projections and512reversals with zero
float-bit or represented-state differences:463curved candidates,49straight,
299reversed orientations,128cookie-ring cases,256keep-centre cases,103active
race-filter cases and14actual Reverse-guard skips. Private report:
`/workspace/port-research/race-ai/road-projection-verification.json`.

`test_original_road_projection.py` runs ASan/UBSan and checks actual straight-road
projection/lateral state, centre-only admission, reverse and source guard skip,
late cookie rejection, invalid segment/nonfinite direction and explicit traffic
rejection. It verifies unchanged navigation and cookie output on rejection.

This is the actual candidate projection provider for the recovered road walker.
It does not itself activate main race AI, traffic AI, a source owner/task or
the grid-query/walker search that supplies the candidate segment.

## Caller-owned projection workspace

The simulation-facing `mw_original_road_project_segment_work` and
`mw_original_road_project_reverse_work` entries borrow one reusable trial block
instead of placing the full navigation/cookie copy on the thread stack. Query
its required bytes/alignment through `mw_original_road_project_workspace_*`;
allocate aligned storage once before simulation, keep it separate from the
navigation, cookies and input vectors, and do not reuse it concurrently or
reentrantly. No initialization or per-call allocation is needed. A road walker
may share it sequentially with another helper's adequately sized/aligned scratch.

The old function names remain convenience wrappers using automatic storage.
They call the same work implementation and retain their original numerical and
transactional behavior. Runtime owners must use the work entries to realize
the stack reduction. The snap wrapper remains unchanged.

The refactor re-ran all512 original candidate InitAtSegment and512 Reverse
comparisons without a float-bit or semantic-state difference. ASan/UBSan tests
also compare work versus wrapper publication, reject undersized/misaligned or
state/input-overlapping storage, and preserve both outputs after late cookie
failure. Report: `/workspace/port-research/race-ai/road-projection-workspace-verification.json`.

Pinned devkitARM ARMv6K/MPcore `-O2`, hard-float, `-ffp-contract=off` object
compilation with `-fstack-usage` gives the following **individual function
frames**, not the complete nested simulation call-chain peak:

| Entry | Stack bytes |
| --- | ---: |
| Previous candidate projection | 2872 |
| Candidate projection work entry | 336 |
| Previous Reverse | 2632 |
| Reverse work entry | 104 |
| Retained candidate convenience wrapper | 2576 |
| Retained Reverse convenience wrapper | 2568 |
| Unchanged snap entry | 80 |

The ARM workspace query returns2540bytes and4-byte alignment. The compiled
objects and `.su` evidence are private under
`/workspace/port-research/race-ai/projection-workspace-dec02/`; the comparison
object uses the pre-refactor source from commit8a3b0d1. Existing nested road
geometry/cookie operations still have their own frames. These measurements do
not establish whole-thread stack safety, hardware FPS or main AI activation.
