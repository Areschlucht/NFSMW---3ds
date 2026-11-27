# Original driving session ownership

`mw_driving_session` connects the existing original driving backend to its
source input producer and persistent wheel/world state. It belongs to the
current port, and does not create another application or driving model.

A tick stages the source owner/settings values, physical body initialization
fields, all four persistent WWorldPos states, sticky surfaces and tire heat.
Persistent source chassis jump time and maximum jump altitude are staged with
them, so a rejected tick cannot advance the airborne stabilizer's history.
The surface catalogue is copied into the session, and surface pointers are
rebound after every snapshot or commit. The original backend stays at its
stable address: copying its parameter structure would invalidate the engine
curve pointers. World providers retain ownership of original triangle/cache
storage, with separate trial storage until commit. No filesystem access or
allocation occurs in these session callbacks.

The numerical order is source begin flags, previous-force body integration,
source force/torque reset and next-interval gravity seeding, complete world
end-body phase, actual source owner/input production, four actual wheel
queries, chassis commands, Wheel::UpdateTime, clear of the two source
wall-steering fields and the original numerical Physics-task tail. The session
directly calls `mw_chassis_tail_apply`: tire heat, jump stabilizer, original
body Resolve, and original sleep/damp/wheel-zero commands. It forwards actual
wake events and force-command counts. The existing backend commits each successful tick individually and
retains time debt for a rejected tick. Session abort restores its wheel, source
and initialization state and aborts the provider's external world/event trial.

Required world and owner providers remain explicit integration boundaries.
`end_body` must run complete source `OnEndFrame`: for state 0, collider update,
clear flag 4, source policy-controlled world contacts and instance constraints,
drag and vehicle sleep; states 1 and 2 instead perform the actual keep-valid
WWorldPos update and retain flag 4. Every branch clears flag 0x400. Required
OBB, ground, dynamic object and car-pair branches must actually be implemented;
an unavailable branch must reject the tick. `tail_world` supplies the actual
collision-body interface presence, ground plane, `IsInGroundContact` and
`HasHadCollision` outputs. It does not override the recovered numerical tail.
The native `mw_vehicle_source_owner_tick` now runs the recovered PVehicle
cache stage before the input producer reads it. It reproduces full 3D signed
and absolute speed, local velocity and slip angle, with explicit constructor,
inactive and missing-interface semantics. Actual source dispatch invokes the
owner before any behaviors, so this occurs after the world/body phase and
before InputPlayer/engine/suspension. `source_owner` is an optional additional
gameplay producer, not a required replacement for numerical cache behavior.
Empty callbacks are not implementations of those systems.
Consequently this adapter alone does **not** activate source handling in the
playable app and does not establish complete original trajectory parity.

The tail reads its body matrix, world linear/angular velocities, speed,
controls and flags from the original produced common-state snapshot. It derives
local vectors using the same original dot-product order as the runtime. It does
not reconstruct this earlier state from the body after wheel bottom-out or
landing commands have changed it. Current accumulators and wheel slips come
from the actual later body/wheel state, as the original tail requests.

The source common-state transform calls `RigidBody::ConvertWorldToLocal`
at 80234F0C, which transposes orientation and calls
`VU0_MATRIX3x4_vect3mult` at 801935A4. Its arithmetic is an x multiply followed
by a y fused multiply-add and a z fused multiply-add. Treating it as a paired
vector dot with a separately rounded x/y sum changes results. The explicit
private-input comparison in `tools/vehicle_common_state_reference.py` executes
4096 unchanged original transform calls with zero float-bit mismatches;
evidence is private at
`/workspace/port-research/driving-session/snapshot-reference.json`.

An optional `after_tail` provider can stage original owner/effect commands or
reject an unsupported consumer. External commit owns dispatch of the actual
owner, collision, wake and effect commands; abort discards all staged commands.

Open requires an already loaded and source-initialized backend, matching
physical/chassis identities, actual initial wheel/body state, an original
ordered triangle view, a complete surface catalogue including its unknown
surface and all external transaction providers. No flat road, visual tyre
proxy, invented material, planar controller or success fallback is supplied.

`python -m unittest discover -s tests -p test_driving_session.py` checks
rejected begins, failed body/getter/final-owner phases, source force reset and
gravity order, actual airborne force/torque/heat/wake, pre-wheel snapshots,
grounded jump reset and original sleep/damp/wheel-zero commands. It also covers
duplicate admission/tail rejection, pointer ownership across copies, commit,
abort and close. Its world callbacks are explicit contract fixtures; the
tests exercise real recovered numerical tail helpers. They do not establish
complete original collision or whole-car trajectory parity.

The source producer boundary tests also reject missing/nonfinite owner speed
caches without changing output, distinguish cached signed speed from current
body projection and route the separate absolute cache to the engine. Run the
private transform comparison explicitly with:

```
PYTHONPATH=tools:/workspace/toolchains/python-deps python tools/vehicle_common_state_reference.py --dol /path/Speed.dol --output /tmp/common-state.json --cases 4096
```

`tools/vehicle_owner_cache_reference.py` additionally verifies 4096 source
cache phases and 62 original task dispatches with zero mismatches. The session
test executes its native cache step without any `source_owner` callback and
checks that abort restores the committed cache. It also checks inactive-cache
retention, missing-interface clear and explicit emulated-mode rejection.
Other PVehicle gameplay such as modeling changes and off-world rescue remains
separate from this normal full-body cache stage and its bounded comparisons.
