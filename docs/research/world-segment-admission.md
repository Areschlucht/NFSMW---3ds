# Original segment grid admission

`mw_world_grid_segment_instances_indexed` implements immutable source WGrid
`FindNodes(Vector4 pair)` (USA802F5FF8) followed by segment
`GetInstanceListGuts` (802F241C). The public API takes the existing persistent
source-ID lookup and explicit original endpoint vectors, exclusion mask and
manager mode0..3. It preserves the first candidate for duplicate source IDs,
node traversal order and first-visit CI uniqueness. Live group activation comes
from the supplied candidates. Static node list0 is independent of manager mode;
there is no dynamic linked-list registry represented here.

Segment indexing intentionally truncates origin-relative coordinates before
multiplying by inverse cell size. It retains original endpoint clipping,
small-component replacement, ceil/floor boundary stepping, equal-distance
Z-first traversal, Gekko square-root caller stages, and original100-node
fallback to a radius1 point query at the original first endpoint. The latter is
the original source algorithm, not a clear-ray fallback. Admission uses the
original XZ segment/sphere comparison and strict vertical interval overlap;
rotated CIs use the source constructed basis and inverse translation stages.

The query allocates no memory. It counts then repeats the immutable traversal
before publishing entries, retaining caller output bytes on capacity failure.
Capacity reports the required count with `original_order=false`; only completed
admission sets that flag true. Output storage must not alias candidates.
Stack storage is101 node IDs plus a2048-byte candidate bitset and scalar state.

`tools/vehicle_world_segment_reference.py` compares the complete unchanged
original FindNodes and admission executions using supplied private DOL/L2RA/NWC
assets. The existing global-position reference accepts general endpoint pairs
while preserving its one-point vertical-height call. Reference adaptations only
preallocate container storage and release allocator ownership at the original
node-budget fallback; grid math, fallback and CI admission execute original
instructions. General traversal also initializes the original r2/r13 ABI bases
for the original ceil/floor routines.

Validation:256 real-geometry cases produced2220 matching admitted CIs with
zero mismatches, covering modes0..3, masks, directions, vertical/zero/short/long
segments, clipping, outside endpoints and original node-budget fallback.
The fixture activates all admitted NWC groups; career activation is supplied by
the persistent runtime lookup, not inferred by this oracle. Private report:
`/workspace/port-research/driving-engine/segment-admission.json`.
Host unit tests cover duplicate-ID first match, ordering, exclusion, strict
sphere/height tangency, zero-length queries and transactional capacity/error
handling; ASan/UBSan pass. The source compiles with strict warnings under the
pinned devkitARM SDK image. No executable payload or interpreter is used by the
native runtime implementation.
