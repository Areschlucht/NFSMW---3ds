# Original global world position and source placement queries

`mw_world_position_global.[ch]` closes the global query path needed before the
owning vehicle's collider cache exists. It uses the actual static WGrid, active
CI snapshot and separate caller-owned scratch; it does not substitute a plane
or visual mesh height. It performs no allocation or file I/O during a query.

Implemented numerical paths:

- WWorldPos.FindClosestFaceInternal 803080AC and source CI-list selection
  803082D4, including raised query, radius-zero admission, cached face reuse,
  actual material/attributes and wrapping usage counter.
- WWorldPos.Update with null collider, including keep-valid and unknown-material
  behavior and exact query-relative ground plane.
- GetWorldHeightAtPoint using a fresh world position with source offset .025.
- GetWorldHeightAtPointRigorous, including the distinct upward vertical segment
  from query Y minus 2 to query Y plus 1000 when the quick query misses. The
  supported static identity-CI specialization retains source segment-space
  transforms, node sphere/strip admission, closest selection and final plane
  intersection arithmetic. Source rigorous fallback returns its normal facing
  downward; the quick path returns its upward normal.

The rigorous strip stage admits a closest intermediate gap greater than -1,
then the enclosing per-instance stage requires it to be strictly positive.
Those two stages are preserved separately. The final intersection ScaleAdd
rounds multiplication before addition.

## Placement callback state

SetVehicleOnGround initializes one WWorldPos with the actual physical body
halfheight and reuses it across all four wheel queries. Call
`mw_world_position_global_placement_begin(context, halfheight)` once before a
placement transaction. Its compatible height callback forwards the original
FindClosestFace bool unchanged and shares that position state. The center's
rigorous query uses its separate fresh .025 world position.

The old callback parameter name `prefer_road` must not be interpreted as a
material selection policy: the source bool controls cached face reuse.

## Ownership and limits

Candidate snapshots must reflect actual collision activation/group state.
Global scratch must not alias candidates or an admitted collider bank's CI list;
global queries can run while a collider cache is retained. Context placement
state must be staged or restarted by the owning placement transaction.

Rotated/scaled CIs, object/dynamic registry branches and arbitrary ray casts are
explicitly outside this static helper. Their absence is not reported as an
ordinary ground miss. This helper does not replace those world collision
systems or prove complete whole-car trajectory parity.

## Original-code comparison

`tools/vehicle_global_position_reference.py` runs unchanged original point and
segment WGrid admission, WWorldPos selection/update, height, and rigorous
CheckHitWorld routines against actual L2RA/NWC geometry. Original allocation and
vector ownership are supplied through preallocated reference buffers. Triangle
padding and unwritten homogeneous lanes are excluded; actual positions,
material/attributes, valid/counter/offset state, planes, heights, normals and
hit/miss outputs are compared.

The final 512-case run passes with zero mismatches for 512 global updates and
512 height calls, including 156 rigorous fallback attempts and 59 fallback hits.
It preserves the distinct strip/per-instance gap conditions. Evidence is stored
in private vehicle-world/global-position-reference.json.
