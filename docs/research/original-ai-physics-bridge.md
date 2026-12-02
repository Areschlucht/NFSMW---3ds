# Original AI controls into source physics

December 2. `mw_original_ai_physics` closes a specific transaction gap between
the recovered OnDriving controls and the existing normalized physics producer.
It does not activate a live opponent, choose a destination or replace road AI.

## The previous gap

`mw_original_race_ai_driver_step` executes original OnDriving8001E8C4 order:
OnReverse, steering, PID gas/brake, observing resulting transmission state
between phases. OnReverse may request an actual reverse/forward gear.
However, `mw_vehicle_runtime.c` explicitly rejects raw `gear_requested`, and
the non-InputPlayer branch of `mw_vehicle_source_produce` only copied controls;
it did not emit an authorized normalized gear request. Mapping AI gas/steer
alone therefore could not connect its source reverse behavior to physics.

The existing batch fixture proves physical nonplayer bodies/pairs, but its
fixed input sequence does not establish a source OnDriving owner or road plan.

## New staged bridge

`mw_original_ai_physics_prepare` runs the existing recovered driver on copies.
Its Shift hook uses original gear-commit8025607C on a private transmission
shadow; a normal source refusal is distinct from execution failure. Following
AI phases see the actual accepted/refused shadow result. No live engine or
driver changes. A second accepted shift is explicitly rejected rather than
collapsing an ordered event sequence into a single request.

The plan supplies normal AI gas/brake/handbrake/steer and retains explicit
caller NOS/time input. It leaves raw gear_requested false. The caller invokes
the real `mw_vehicle_source_produce` exactly once with that plan input, then
`mw_original_ai_physics_bind` injects the accepted authorized source gear
request into its normalized result. The existing Physics step performs one
real commit/event, not another speculative OnDriving callback. Binding rejects
human/InputPlayer owners, stale transmission/physical identity, mismatched
controls, missing normalized producers and duplicate gear requests.

The encompassing body/world/batch transaction must publish `next_driver` only
after its entire physical tick commits. A late steering/producer/world failure
must discard the plan; this helper does not publish AI state or events itself.
Vertical steering is explicitly rejected when nonzero because the current
car runtime has no corresponding consumer. No controls are silently dropped
or clamped into a different source result.

## Verification

Host ASan/UBSan tests cover accepted reverse feedback, unchanged live engine
and driver, identical one-time original gear commit, late PID failure, stale
state, human-owner rejection, mismatched controls, duplicate bind and no-shift
forward operation. Existing original AI control tests continue to pass.

`verify_original_ai_source.py` compiles the complete existing source runtime
with the staged BMW career-start profile and actual NVP owner data. Its fixture
executes one real source producer call, binds the original reverse request,
compares its single actual gear commit with the feedback shadow, and confirms
the live engine remains unchanged while staging. Private report:
`race-ai/ai-source-bridge-dec02/report.json` under port-research.

These are source-composition/transaction checks, not a new whole original
AI oracle. The underlying OnDriving/gear arithmetic retains its existing
bounded original-execution evidence and limitations.

## Remaining live integration

The session currently calls `mw_vehicle_source_owner_tick` and then the base
source producer directly. Connecting this bridge requires a genuine admitted
AI behavior/transaction owner at the correct original task boundary. Do not
accept arbitrary raw gear input for humans to bypass that requirement.

Original AIVehicle.OnTaskSimulate8001CD34..8001CDC8 first queries its owner
interface and virtual active predicate, then requires drive flags+D4 nonzero
before dispatching the owner OnDriving virtual. Its global scheduling and
actual runtime ownership still need integration. AIPerp's separate0.5second
think task must not be substituted for OnDriving or the physics tick.

Actual world producers remain blockers: UpdateRoads80021A28 (0x6C4bytes),
WRoadNav.FindClosestSegmentInd80300938 (0x9C4),
AIActionRace.UpdateNavPos8001A188 (0x2B0), and
WRoadNav.UpdateOccludedPosition802FF654 (0x1110). The already recovered
lane/route/cookie helpers do not supply those active-road/avoidable/occlusion
owners. No empty callback, geometric waypoint follower, fake roster or
invented speed/skill is inserted by this bridge.
