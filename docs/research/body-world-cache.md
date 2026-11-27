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

## Original 2D instance contact producer and owning geometry

`mw_body_ground2d.[ch]` now implements the numerical `DoInstanceCollision2d`
producer and its complete response/correction path. It traverses actual ordered
box/mesh views, transforms original points, calculates the original angular and
horizontal motion query allowance, and queries real source-ordered triangles
through the shared copied WWorldPos. There is no flat-ground fallback. At most
16 contacts are admitted, sorted by descending penetration with source tie
order, then passed to the ground solver. Surface lookups stop at the first
reacting packet, matching the source traversal. The caller records the returned
count as actual leversInContact.

The final position correction separately rounds multiplication before addition.
A fused multiply-add here matched most inputs but failed original comparisons
at two source terrain placements; preserving the actual ScaleAdd leaf closes
those mismatches.

`mw_body_ground_geometry_open` owns original numeric child primitives and mesh
vertices. It uses the existing validated BND decoder and original box padding;
materials resolve through the caller's complete pure source catalogue. It
preserves constructor list order: spheres prepend, boxes append, meshes append.
Its full primitive radius uses all primitives, including those skipped by wall
or ground traversal. This radius feeds the real collider query rather than an
artwork radius. Mesh views point inside the owning object, which must stay at
its final address. Unsupported root-only bound paths and capacity overruns
reject explicitly.

`tools/vehicle_ground2d_reference.py` executes unchanged original Do2D,
WWorldPos sampling, sorting and correction. With original attributes/body specs,
it additionally executes unchanged nested ResolveGroundCollision/React16 and
captures the actual collision event. It also executes original PrimitiveList
construction to compare owned primitive ordering and radius. Fixtures use
original map triangles and BND vertices; owner getter, list activation and
original allocation remain explicit boundaries. Mixed stress fixtures activate
an otherwise unused source box ground path. This is not a claim that those
stress flags occur on the original BMW.

## Source collider setup and owner fields

`mw_body_world_collision_mask` reproduces PVehicle.LoadBehaviors' actual mask
producer: HUMAN0/RACER3/REMOTE6 use 0, COP2 uses 0x80, other classes use 0x40.
The original stores that field in RBComplexParams+34; RigidBody passes it to
WCollider.Create with shape1/type0x1c. The compare/branch source comparison has
1,043 cases and zero mismatches.

UpdateCollider refreshes at body position with max(full primitive radius,3),
keep-valid enabled, then updates the actual owner WWorldPos/ground plane against
that collider. Type bits 4/8/0x10 request barriers/triangles/OBBs. OBBs come from
WGrid object category2 and its actual object registry, rather than collision
instance flags. Unsupported registered/dynamic object branches remain separate
requirements.

HasHadCollision tests any body flag in 0xC. Base ground contact tests actual
leversInContact; RBVehicle additionally checks the suspension's actual wheel
contact getter. DeadOnWheels initializes to zero; the source task accumulates it
only for a destroyed nonplayer with more than half its wheels touching ground,
otherwise resets it. These owner values must follow actual source updates.

Final owning-geometry comparison: 502 original-map cases from 512 requested
(10 source mesh selections had no admitted faces), with 1,800 contacts and 8,152
queries. Every packet producer, complete body correction/velocity/angular
response, source surface lookup count and all 144 emitted events match unchanged
original code. Fixtures cover 53 BND packages, 48 matching owned BND/body-spec
geometries, 63 source body specs and 47 source surfaces. Original PrimitiveList
constructor order/radius comparisons also pass for those 48 owned profiles.
Private evidence: vehicle-world/ground2d-owned-reference.json and
vehicle-world/collision-mask-reference.json.

Additional audited wrapper policies matter to integration: normal players'
CanCollideWithWorld returns true directly after the traffic-specific path;
player CanCollideWithGround uses the base no-ground flag/status-zero rule.
Nonplayer ground suppression has additional actual suspension/object-contact
conditions. Traffic below squared speed 4/225 runs world collision every fourth/
second frame unless it had a collision. IsSleeping is specifically status 1,
not every nonzero status. None of these owner interfaces should be replaced by
inferred render visibility or distance rules.
