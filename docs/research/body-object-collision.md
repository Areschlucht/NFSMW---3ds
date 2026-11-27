# Source dynamic body collision

The current devbuild has a native numerical implementation of the original
rigid-body object collision path. This is shared two-body response, rather than
a player bounce against a visual car box. Native callers must supply the actual
body owner, original physical package and class policies. This does not establish
whole-game driving equivalence.

`mw_body_object_collision.h` exposes the original numeric Moment constructor,
complete dual-body React, base and RBVehicle collision modifiers, Separate,
complete object-response wrapper, complete source primitive overlap iteration,
and checked reaction packages. `mw_body_object_grid.h` supplies the original
64-body sweep-and-prune registry and its oriented pair traversal. These modules
are used by the separate batch session integration; they do not replace the app
with another demo.

## Original ownership and order

- `Moment.React` is 80084690–80085CB4. Both 276-byte moments change. The object
  wrapper requests 32 iterations; the previously recovered static-world solver
  uses a different entry and pass count.
- `RigidBody.ModifyCollision` 802369B8 uses the other body's actual IsImmobile,
  OBJ_MOMENT_SCALE.xyz and its fourth mass-scale component, attached body flag 2,
  mDetachForce and fixed-CG flag 80. A detach force is not brake-pedal input.
- `RBVehicle.ModifyCollision` 8023C6A4 includes animation immobility, the actual
  player/suspension wheel-count rule, source collision reactions and the real
  type 2 attribute1F989F01 path, then mCollisionMass and mCollisionCOG overrides.
  `ChooseReaction` 8023C558 distinguishes front/rear and oblique/direct contact.
  RBCop.ModifyCollision 8023E5F0 is a 32-byte forwarding wrapper with no added
  numeric writes, so this policy also covers actual cop bodies.
- `Separate` 80236AC8 changes both body positions and the solver contact point.
  It uses velocity weighting only for two source simable-type 2 owners. Other
  movable pairs use source physical mass weighting. Its threshold is the exact
  original 1e-6 constant.
- `ResolveObjectCollision` 80236D10 runs both DoPenetration policies, builds
  source friction and normal-oriented elasticity, applies both class modifiers,
  then separates and solves. The 128-byte ECollision payload retains the
  original input contact point, rather than the separately corrected solver
  point. It includes both identities, materials, local arms, old velocities,
  impulse magnitudes, friction state, immobility and detachment bits. The native
  result also reports attachment notifications for the real event owner.
- `OnObjectOverlap` 802380F4 visits the full source primitive list, requiring
  runtime flag 2 and excluding flag 8. Spheres prepend and boxes append during
  original package construction; a wall-filtered primitive list is insufficient.
  A's geometry is constructed once for each outer primitive and remains the
  aliased intersection output across B's inner list. B's geometry is rebuilt
  after each response, so a position correction affects later contacts.
- `RBGrid.Add` 80232198 registers four X/Z sweep endpoints. New equal-valued
  endpoints insert before existing ones. `RigidBody.Update` 80239134 sorts
  endpoint history with strict comparisons; sorting current positions with a
  generic stable sort would produce different equal-coordinate pair ordering.
  The cheaper axis is chosen from the prior endpoint adjacency counters; ties
  choose Z. Pair orientation follows the chosen minimum endpoint order.

The base constructor registers a body before child collision geometry exists:
802330B4–802330E0 uses RBComplexParams.finitPos and the square-root length of
fdimension. Later UpdateGrid uses the complete primitive-list radius. The
registration API keeps these two radii and actual constructor ordering explicit.
Every body's OnBeginFrame/integration must complete before pair traversal, and
all pairs must complete before any body's OnEndFrame. UpdateGrid clears source
world/object collision bits 4/8 before those phases.

## Real vehicle reaction data

`build_body_object_reactions.py` exports private NRX1 records for all 31 source
collisionreactions collections and NRB1 goal bindings for all 23 aivehicle
collections. Both formats retain the uploaded ATTRIBUTES revision SHA, checked
length/CRC and source collection identity. No game data is committed.

The source record is 24 bytes: Elasticity, RollHeight, WeightBias, MassScale,
StunSpeed and StunTime. The 96-byte layout order is rear-side, front-side, front,
rear. The full vehicle modifier consumes the first four fields; the later stun
consumer remains a distinct behavior owner.

AIVehicle.SetGoal 8001D704 updates reactions only when the goal changes and the
actual DriverClass is 1–3. It reads the actual AI profile's489212DA array of
`{Goal, Reaction RefSpec}`, takes the first matching goal, then uses fallback
75A2BCD7 if none matches. Native selection preserves unchanged-goal/no-owner
update and empty-reference clearing.

The initial race goal is source string AIGoalRacer, hashed by unchanged original
801956E8 to 08D0D8A7. Racer profile A6ABC921 selects reaction 71B9AF3D for this goal;
using that AI profile's default reaction would be incorrect. Non-helicopter
StartPursuit selects AIGoalPursuit 492916A2. Ordinary cop profile A9811B93 uses its
fallback A9811B93 for that goal. Choppers select AIGoalHeliPursuit B79FDFD7 instead.

RBVehicle constructor8023BA58 establishes collision CG/mass 0, object collisions
true, invulnerability 0 and last penetration 0. StartRace, QuitRace and StartDriving
set invulnerability(type 0, seconds 0) and enable object collisions. The separate
DisableSimplePhysics transition sets(type 4, seconds 1), which its owner must retain.
A concrete exceptional mass setter exists in EPursuitBreaker801E0F30–801E0FAC:
when enabled it installs actual body mass times the source global multiplier;
when disabled it restores collision mass 0. This is not a normal NPC mass scale.

## Verification

Offline tools execute unchanged uploaded original functions and compare native
C outputs. Private reports live under `/workspace/port-research/vehicle-world`.
Each report states its exact boundaries. The reference is a bounded Gekko model,
not a hardware replay or whole-car trajectory comparison.

| Stage | Original comparison |
| --- | --- |
| Numeric constructor + dual React |2,048 cases,1,041 hits, zero complete two-moment mismatches; actual 32-pass setting included |
| Separate |2,048 cases,394 corrections, zero both-position/contact mismatches |
| Full base + vehicle modifier |2,048 cases, all 31 real reaction profiles plus numerical stress, zero complete moment mismatches |
| Full shape 0/box/sphere dispatcher |2,048 cases,691 hits, zero defined-field mismatches across input orientations and all output aliases |
| Post-modifier object response |512 cases,74 events, zero both-body/event mismatches |
| Full base-class object wrapper |512 cases,63 events, zero both-body/event mismatches |
| Persistent sweep registry |512 frames,20,376 oriented pairs, zero endpoint-order/pair-order/body-flag mismatches |
| Constructor sweep registration |128 persistent frames,5,530 oriented pairs, zero endpoint/order/flag mismatches |
| AI goal reaction binding |2,208 cases over all 23 actual AI profiles, zero mismatches |
| Full primitive overlap + response |1,024 cases over 48 actual BND/NBS/mass/inertia/material profiles,4,528 tested primitive pairs,432 contacts,294 events, zero mismatches |

The shape dispatcher preserves the original coincident-sphere branch, including
its unusual repeated point.x overwrite. Original box/box code80089CE4 also copies
the uninitialized fourth word of a stack Vector3 into collision point.w. The
physics consumer reads xyz. Native initializes this unowned word; comparison
excludes that specific uninitialized word (three observations in 2,048 cases),
while retaining all defined geometry and all emitted event fields. ECollision's
unused low 24 type bits likewise come from uninitialized source storage and are
cleared natively; every defined type flag is compared.

The ordinary physical compound/wall/modifier host test also passes after the
shared Primitive.SetCollision producer was extracted into
`mw_vehicle_world_geometry_shape` for the full object list.

## Remaining boundaries

- RBTractor/RBTrailer have separate source object modifier overrides, and
  RBTractor has a distinct admission override. They must not be admitted as
  ordinary RBVehicle until those source policies are recovered.
- RBSmackable.CanCollideWith includes real Articulation.IsJoined suppression.
  It must be supplied by a real joint registry before that class is admitted;
  labeling a smackable BASE would incorrectly bypass its source override.
- Real collision queue consumers still own damage, destruction, stun, sound,
  effects, player reaction and attachment notifications. A contact or large
  impulse is not a destroyed police car.
- WGrid managed dynamic collision instances and the world OBB phase are distinct
  from moving car RBGrid pairs. RigidBody/RBVehicle constructors and WCollider
  Create/constructor register query colliders, not WGrid managed dynamic elements.
  A moving-car count must not be used as evidence that dynamic world CI objects
  exist. Conversely, actual dynamic world instances must not be omitted.
- The batch caller owns real source body creation/destruction/index assignment,
  live policy producers, temporal phase order and final event drain. Multiple
  independent one-car ticks are not a faithful batch scheduler.
- Source ray/world hit queries for police LOS are not supplied by these modules.
  Vertical ground queries and wall-response packets must not stand in for LOS.

No whole-game 1:1 claim follows from the independently verified numerical stages.
