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

## Driving-world ownership bridge

`mw_driving_world_pursuit_ray` validates ready state, rejects an active numerical
trial, and compares actual collision activation against the world's snapshot on
every query. It then binds the already owned grid/lookup/scratch for that one
synchronous call with the original perception exclusion mask0. No borrowed
callback context survives activation replacement or arena compaction.

`mw_driving_app_pursuit_ray` exposes the same callback at the stable app address.
It requires an existing world, rejects app advance and active session trials,
and performs no lazy world construction or I/O. Both are signature-compatible
with `MwPursuitWorldRay`; live cop ownership is still not wired in main.

The shared host module list and both SDK build lists include the ray service
modules. Real private-input ASan/UBSan integration checks passed: the world
harness ran600ticks against6,657 admitted instances and tested collision
readiness, arena/activation snapshot changes, and query refusal inside a trial;
the app harness ran1,560ticks/115events/184wallcontacts and verified reentrant
query refusal from its active advance callbacks. A fresh pinned-SDK streamed
build `nfsmw-rockport-pursuit-service-dev.3dsx` linked successfully. Private
reports are driving-session/pursuit-world-guard and pursuit-app-guard.
