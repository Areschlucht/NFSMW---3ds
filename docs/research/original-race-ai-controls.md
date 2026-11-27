# Original AI control stages

`mw_original_race_ai` supplies recovered control and speed stages:

* Complete `AIVehicle::OnGasBrake` at `8001E4E4..8001E8C4`.
* Complete `AISteer::GetDesiredSpeedToTarget` at `8002C314..8002C3C0`.
* Complete `AIVehiclePid::OnGasBrake` at `80025DA4..80026158`.
* Complete `AIVehiclePid::OnSteering` at `80026158..80026854`, including its
  base `AIVehicle::OnSteering` reverse-override branch.
* Complete `AIVehicle::OnReverse` at `8001DEE0..8001E0E4`.
* Complete `AIActionRace::GetPotentialSpeed` for normal-race/drag owner state
  (`bIsPursuitMode=false`).

The gas/brake stage accepts actual source owner/interface values: drive flags,
IInput/ITransmission presence, desired and current speed, driver class, current
gear, IsReversing, InShock, and the owner's reversing-speed/steering-behind
flags. It emits the original ordered control and gearbox commands. Four initial
commands clear gas, brake, handbrake and vertical steering. Subsequent source
branches handle neutral during shock, reverse/forward shifts, steering-behind
gas plus handbrake, full gas/brake, and coasting. The command list is explicit
so admission failure cannot accidentally change controls or transmission.

The target-speed helper uses original catch-up arithmetic and original mph
conversion constant. For negative distance error, it applies a 10 mph lower
bound; for nonnegative error it limits the result to the greater of 25 mph and
1.2 times target speed. It is a target-relative stage, not a replacement for
`AIActionRace::GetPotentialSpeed`, road navigation, or race strategy.

The original `AIVehicleRacecar` vtable selects the PID OnSteering and OnGasBrake
overrides at slots `+80/+88`. Its constructor calls AIPerpVehicle; the numeric
PID constructor creates four-sample velocity-error histories with frequency30,
five-sample body/heading-error histories, and a Complicated adaptive controller
with the actual source coefficient clamps/gains. The native implementation owns
these arrays and stages changes atomically; it does not substitute a fixed
steering gain or a guessed throttle PID.

Source `OnDriving` at `8001E8C4` orders OnReverse, OnSteering, then OnGasBrake.
Dispatch reverse-phase Shift commands through the actual transmission before
querying the following phases' IsReversing result. `mReversingSpeed` is its own
source owner flag and does not mean the same thing as IsReversing.

The runtime integration endpoint is `mw_original_race_ai_driver_init/step`.
Driver state owns both PID states, current IInput scalars, and the reverse/behind
flags. Initialization requires the actual control/owner seed. A Shift callback
reports execution success, while transmission_state reports actual feedback:
a refused shift must not pretend the requested gear took effect. Driver state
and output commit atomically; the enclosing transaction also aborts any external
trial gearbox mutation if a later phase rejects. Navigation SetDest commands
remain explicit output for the actual owner to commit.

The complete original OnDriving plus its reverse/PID steering/PID gas stages
passes 4096 calls, including 4064 continuation steps, with zero state, float-bit
or command mismatches. This includes 707 requests and 137 refused shifts. Actual
shift acceptance/refusal remains an explicit physical-consumer boundary, so
these tests do not claim a validated original gearbox policy or full trajectory.

PID steering uses actual rigid-body speed-XZ/position/forward/velocity, original
five-sample errors, the original heading-error graph, adaptive MIT state, source
WorldTimer, and the source low-speed coefficient tables. `mw_ai_adaptive_pid`
supplies compared original adaptive arithmetic and original asinf behavior.
The reverse-override base path uses the actual WRoadNav position selected after
`UpdateOccludedPosition(true)` when DRIVER_TRAFFIC (class 1) applies. That world/navigation
producer is an explicit boundary; a fitted point must not be labeled its output.

The normal-race potential-speed helper executes original curvature/grip/top-speed
arithmetic, source cornering/speed skill tables, actual attrib0xEC57E16B multiplier,
and optional pursuit GetIsAJerk. The distinct pursuit-target strategy is not
included by the normal-race API. Actual `AIActionRace::ComputePotentials` owner
grip/top-speed and normal desired-path/curvature/skill producers remain separate
requirements. The current native route controller's guessed tuning must not be
silently treated as these actual source values.

`tools/vehicle_race_ai_reference.py` executes both entire original functions
without instruction changes. External interface getter values are supplied
explicitly, and the original gas/brake/handbrake/vertical-steering/gear commands
are captured in order. In 4096 calls to each original function there are zero
float-bit or command mismatches. Coverage includes 176 shifts, 1321 gas commands,
533 brake commands, 939 handbrake commands and 2168 gated calls. Private report:
`/workspace/port-research/race-ai/original-control-verification.json`.

This validates bounded original stages, not complete race AI, complete vehicle
trajectories, road behavior or hardware performance.

Additional unchanged original comparisons pass:

* 4096 PID gas/brake calls, including4064 persistent continuation steps, with
  every velocity-error history value/counter and control command matching.
* 4096 PID steering calls, including4064 continuation steps, with all error and
  adaptive history contents/counters, coefficients, controls and behind flags
  matching. Coverage:3371 PID calls,210 base reverse-override calls,57 SetDest
  updates,515 gated calls.
* 4096 OnReverse calls, including308 forward and72 reverse shifts, with exact
  owner-state/command matching.
* 4096 normal-race/drag potential-speed calls with exact float-bit matching.

Both complete derived AIVehiclePid constructors also execute unchanged in the
reference, with base AIVehicle owner registration supplied at its explicit
boundary. Normal and human-drag configurations match all source coefficient
clamps, gains, history constructors, initial throttle/previous-speed values and
body/heading error state. The human-drag clamps require IVehicle::GetDriverStyle()==STYLE_DRAG (1)
and GetDriverClass()==DRIVER_HUMAN (0). Normal AI racers use STYLE_RACING (0),
DRIVER_RACER (3), and normal clamps.

`maximum_steering` is the actual ISuspension::GetMaxSteering interface result in
turns. It is not the raw TIRES.STEERING attribute. Source Steering::Reset sets
Maximum to 45 degrees. GetMaxSteering returns Maximum times 1/360. AI suspension
sets Maximum to 45 for driver style 1, otherwise 45 times TIRES.STEERING; this
value persists between Physics and the next AI task.

Original road geometry is available through `mw_original_race_ai_road_spline`
and `mw_original_race_ai_spline_sample`. Entire original BuildSegmentSpline,
EvaluateSpline, both derivative functions and EvaluateCurvatureXZ match across
all 6538 actual Rockport road segments: 6538 calls to each function, zero
float-bit mismatches. These accept the actual packed 22-byte segment and
referenced node positions. They do not fit tangents, estimate curvature from
waypoint angles, or choose a native connection and call it original navigation.

`mw_original_race_ai_seek` recovers GetSeekAheadPosition's source cache, filters,
and lookahead production. Road updates happen even on cached calls. The original
cache refresh threshold is 0.33 seconds; lookahead is min(8+speed*7.8,500) in
source units, with the original optional pursuit GetIsAJerk factor. The temporary
nav uses lane type 3, path type 0 and nav type 2. All 4096 original calls match
cache state and ordered world commands, including 3178 cached calls, 83 invalid
nav results and 835 refreshes.

Seek world providers remain mandatory actual operations: UpdateRoads, construct
and clone current navigation, path/nav type writes, IncNavPosition, and destroy.
These participate in the caller's world transaction. Successful empty callbacks
or a fitted destination do not complete that implementation. Full WRoadNav
route selection, lane changes, cookie trails and occlusion remain separate world
work; the currently native route policy remains distinct from the recovered
source control, geometry and scheduler stages.

AIPerpVehicle constructs its separate think task with interval 0.5 seconds,
phase 0 and TASK_FRAME_FIXED. OnDriving runs through OnTaskSimulate; these
different update schedules must not be replaced by an arbitrary render interval.
The public control functions take actual source dt and WorldTimer explicitly.

`tests/test_original_race_ai.c` also checks rollback after a late steering PID
failure, unchanged histories for a gated call, source staging controls, seek
callback ordering, cached road updates and rollback/cleanup on advance failure.
It also checks an accepted reverse command followed by a late driver rejection,
and verifies that the outer transaction retains responsibility for the external
trial gearbox. Host ASan/UBSan and a devkitARM ARMv6K strict-warning object
compile pass for the composed source module.

### Original road bounds and AI suspension owner branch (2026-11-27)

`mw_original_road_nav` now ports complete numeric SetBoundPos80302910,
SetControlPos80302330, RebuildSplines802FD644, EvaluateSplines802FD6CC and
UpdateLaneChange803040F8. Original 22-byte segments,32-byte nodes and64-byte
lane profiles are used directly. SetBoundPos retains original drivable-zone
masks, direction-dependent lane ordering, half-width padding and edge clamping.
Control handles retain original compressed vector scaling and the **.01 metre**
minimum chord length (not a fitted road-length estimate).

Unchanged-source comparison on every6538 actual road segments passes13076
SetBoundPos calls,13076 SetControlPos calls,6538 rebuilds,6538 evaluations
and6538 lane changes with zero float-bit/state differences.691 distinct actual
profiles are exercised. Private reports are
`/workspace/port-research/race-ai/road-nav-bounds-verification.json` and
`road-nav-geometry-verification.json`. These stages do not yet provide full
route choice, cookie-trail evolution, occlusion or a connected race AI owner.

The current runtime also has the actual SuspensionRacer steering-owner branch:
DoSteering80248A78 uses human steering only when mHumanAI is non-null and its
IsPlayerSteering virtual result is true. Otherwise DoAISteering80248A34 stores
45 degrees for drag style1, or rounded(45*TIRES.STEERING), then returns the
separately rounded products maximum*rawSteering*(1/360).4096 complete original
calls match all output/stored bits. Ackermann, wall steering and subsequent
wheel routing remain common source stages. Private report:
`/workspace/port-research/race-ai/ai-suspension-steering-verification.json`.

MwVehicleSourceContext explicitly owns actual InputPlayer behavior and
IHumanAI interface state; NPC class alone never selects this branch. When
InputPlayer is absent, ai_controls_present must admit already-produced source
AI controls; pad snapping, auto-reverse and coast braking are skipped. The
local-player initializer retains its actual human behavior/interface state.
This prepares the shared physics consumer; it does not activate NPCs before
original navigation/driver producers and multi-body scheduling are ready.
