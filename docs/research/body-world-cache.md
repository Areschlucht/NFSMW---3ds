# Original body/world and collider cache work

These helpers belong to the existing port. They do not activate a separate demo
or replace the devbuild's controller until its complete world provider exists.

`mw_body_world` preserves original begin-frame flags, clears consumed forces only
after integration, and seeds gravity for the next interval. Its static-wall helper
runs the source penetration correction, player collision modifier, 16-pass
response, and numerical collision event. Event identities are portable keys;
actual event dispatch remains the caller's responsibility.

The original `GetLocalVector` event-arm calculation uses a fused Y product added
to the rounded X product, then a fused Z product. The source Dot leaf rounds the
X and Y products separately. Reusing Dot produced 128 event-only mismatches in
4,096 cases despite matching body velocities. The event path now preserves the
transform's arithmetic order. The complete 4,096-case rerun passes with zero
mismatches, including all 2,058 emitted collision events.

`mw_world_cache` exposes actual NWC instances, the original L2RA static WGrid,
source cache admission/order, barrier distance ordering, and collider region
refresh policy. Original grid/admission comparison: 100 cases, 7,531 loaded CIs,
1,907 admissions, zero mismatches. Dynamic grid insertion is not represented.

`tools/vehicle_collider_cache_reference.py` executes unchanged original
Refresh/GetUpdateMask/InRegion/CalcNewRegion and GetBarrierList routines against
private input files. Cache mutation/fill and preallocated storage are explicit
boundaries. Barrier fixtures use ordered subsets of actual source identity-basis
CIs. The original barrier packet's two unused padding bytes are excluded from
comparison; all meaningful endpoint, flag, inverse-length, material, distance,
and list-order words are compared. The 1,024-case
comparison has zero region or barrier mismatches, covering 3,506 eligible source
CIs and 1,519 barrier admissions, with region inputs spanning source-sized world
coordinates. It does not claim allocation behavior, original career activation,
or arbitrary transformed CI support.

## Remaining integration requirements

- Actual collider CI/barrier/triangle/OBB cache production with source ordering.
- Ground constraints and 2D/3D body-instance collision branches.
- OBB/object responses, dynamic grid insertion and moving-body pairs.
- Original event consumption by owners, damage, breakables and other systems.
- Whole sequential body/wheel/engine traces on actual terrain.

Original OnEndFrame for status 0 orders collider update, clear body flag 4,
world collision when the collider is nonempty, drag, sleep policy, then clear
flag 0x400. Status 1/2 instead updates the body WWorldPos with the actual owner
position and ground-normal outputs; it retains flag 4 and skips collision, drag
and sleep. Every branch clears 0x400. Wall contact sets flag 4
regardless of whether a positive impulse event is emitted. A caller must not
clear that flag after contact response or silently report a missing collision
phase as successful.

## Ordered body/ground response

`mw_body_world_ground` now implements the complete numerical
`RigidBody::ResolveGroundCollision` (80235AA8). Its 48-byte packet layout carries
source lever, body material, normal, penetration, local arm and surface material.
The API takes the resolved surface `GROUND_FRICTION` explicitly and retains
source packet order. The port bounds an input batch to 32 packets; that is a
portable API budget, not a claim about a source maximum.

The helper applies original ground elasticity, ground moment scale and friction
pair, then runs the original 16-pass body response. Separating packets are
skipped. The first reacting packet commits velocity/angular velocity and one
original ground collision event; later packets are not solved or summed. The
source event uses the producer's local arm unchanged. This function does not
translate position or set wall collision flag 4. Penetration correction belongs
to its actual caller, outside this helper.

`tools/vehicle_body_ground_reference.py` compares the entire unchanged original
function, with an independently executed source Moment constructor. The harness
has optional original attribute/body-spec inputs and alternates original
coefficients with wider stress inputs. Source packet geometry and ordering are
explicit inputs; generated stress contacts are not advertised as real map
contact traces. Source 2D admission still needs its original WWorldPos sampling,
packet sorting and position correction; source 3D instance and OBB paths remain
separate requirements. The audited 2D caller admits at most 16 packets, records
its actual contact count, sorts descending penetration (retaining equal ties in
the small insertion-sort path), solves, then applies its separate correction.

Ground comparison results: 2,048 stress cases and 2,048 mixed source/stress cases
both pass with zero mismatches. Each run exercises 2,577 source packet queries,
1,317 emitted events, 731 no-reaction batches, and successful selection at every
index 0 through 7. Mixed fixtures include all 63 exported original body profiles
and all 47 original SimSurface ground-friction collections. These are complete
solver-call comparisons, not whole-car trajectories or completed map collision.
