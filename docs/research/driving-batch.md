# Original multi-body source task ordering

`mw_driving_batch` implements one shared transaction over admitted source
vehicle sessions. It leaves the single-player application's normal stepping
entrypoint intact. Batch-owned sessions reject individual scheduler advances.

The order is:

1. Every actor's full primitive Prepare and OnBegin/integration/force reset.
2. Original persistent64-slot RBGrid update, collision-flag clear, exact
   sweep/prune pair order, and complete source OnObjectOverlap responses.
3. Every body's original static-world OnEnd, constraints, drag and sleep.
4. Every actor's source owner cache/Input/engine/suspension/chassis Physics.
5. One global ordered ECollision drain after all numerical phases succeed.

`mw_vehicle_runtime_physics_step` exposes the existing Physics behavior body
without calling SimStart a second time. The normal runtime step composes its
original body path and this unchanged behavior body. Session tick APIs hold
stable-address staged state/actors; all affected worlds retain their committed
cache banks until the entire batch succeeds.

The original constructor registers RBGrid endpoints before detailed child
geometry exists. Each actor therefore supplies its actual constructor call
rank, initial position, initial source radius and64-slot registration index.
Batch construction requires newly created actors with no elapsed ticks/debt;
it does not fabricate the endpoint history of an actor already simulated
individually. Later UpdateGrid uses actual full primitive-list radius. Cars'
WCollider constructors register query objects, not WGrid managed dynamic CIs;
that separate unsupported world-object registry is not silently enabled.

Dynamic collision policies carry the actual owner metadata, collision COG/mass,
reaction collections, invulnerability and detach state. Peer-specific values
are assembled for each oriented pair from the staged bodies and actual
suspension/vehicle owners. Source registration order is independent of visual
NPC ordering. Constructor defaults are proven numeric inputs; they are not a
replacement for later AI owner calls to SetCollisionMass/COG/PlayerReactions.
Attachment notifications and unsupported body classes reject rather than
pretending a deferred event fully implements their immediate owner changes.

The global queue contains moving-pair records first, followed by each body's
OnEnd records in source list order. Original numerical suspension listeners
run against the completed Physics states at source Sim time. Per-world
publishers are deferred; the shared observer sees every actor committed before
receiving any records. Failed phases restore all earlier trial bodies, wheel
and owner caches, world cache/event banks and RBGrid history; time debt remains. Closing the batch transfers any retained debt back to every
member backend, rather than discarding a fractional or failed step.

## Private-input integration evidence

`tools/verify_driving_batch.py` exercises actual staged opening BMW physics,
full BND/surfaces, original Rockport collision and terrain placement. It uses
one human source owner and one live RACER3 owner with the recovered AI steering
and base world-collision policies. The second car's test position is offset
3.2m from the real source event start to exercise contacts. Commands are fixed
numeric fixtures at the AI input boundary; this does not claim live original
navigation or actual original race starting-grid placement.

The600-tick fixture with the actual active-race reaction collection71B9AF3D
produced640 moving collision events. A deliberately late
second-actor Physics failure left both committed bodies, session caches, world
stats and penetration history unchanged and published nothing. Subsequent
steps retained source scheduler debt and produced one shared drain per tick.
The same fixture passed ASan/UBSan. These are native integration checks, not
an original full-game trajectory comparison. The component source oracles for
RBGrid, geometry/modifiers/shared response are recorded separately.

Live NPC activation still requires genuine driver/navigation outputs and
post-constructor owner settings. Traffic has no normal-racer induction NVR;
its body-only/special behavior task must not be replaced with a fabricated
normal powertrain. The current main retains its validated source player path
while these batch participants are integrated.
