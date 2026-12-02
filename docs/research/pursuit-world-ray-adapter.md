# Pursuit world-ray adapter

`mw_pursuit_world_ray_query` now implements the existing `MwPursuitWorldRay`
callback using `mw_world_raycast_grid`. It forwards the actual source mode3
endpoints from `mw_pursuit_sight_can_see`; the sight owner retains its original
half-metre endpoint raise, range/cone tests and sample timing.

The activation owner supplies a coherent grid, immutable source-ID lookup,
separate caller-owned scratch and actual exclusion mask through
`mw_pursuit_world_ray_bind`. It must invalidate before any activation replacement
or collision arena compaction, then rebind only after activation succeeds.
No renderer position, flattened CI list, allocation, I/O or heuristic clear-ray
fallback is introduced. Scratch is for a single query at a time.

The callback publishes `actual_hit` only after a completed query. Budget,
malformed bank, unsupported instance and unbound/invalidation failures return
false without changing that output. The existing sight consumer stages its
updates and rolls them back on false, including seen age, refresh timer and
hidden latch. A completed empty ray or genuine geometry miss returns a valid
clear observation.

`tests/test_pursuit_world_ray.py` compiles the complete adapter/grid/geometry/
perception path with strict warnings, ASan and UBSan. It tests a real source-grid
fixture with two collision identities, blocking walls, clear rays, capacity
failure, invalid modes, malformed and unsupported banks, invalidation and
unchanged perception state on failure.

This module is not activated in `rockport_main.c`. Original mixed-mode query
comparison now passes 1,024 static identity cases (see raycast-geometry.md).
Dynamic/rotated collision domains, coherent live world ownership, real
cop roster/update ownership and full pursuit lifecycle still need integration.
The adapter alone does not establish a working opening chase.
