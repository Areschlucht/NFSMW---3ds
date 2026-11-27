# Original animated vehicle destination

`mw_nis_vehicle_consumer` implements the complete numeric method
`SuspensionSpline::SetNISPosition` at `80252E74..80253620`. Its input is the
original Bond animation matrix after the rigorous terrain query and ground+5
adjustment. This is a physics request, not the final rendered transform.

First pose requests actual vehicle reset with incoming translation and forward
row, records the incoming matrix and zeros linear/angular velocities. The reset
provider must perform actual vehicle placement and speed/behavior/suspension
resets with real ground data; arbitrary visual placement is insufficient.

Execution failure and the original reset's logical false result are distinct.
Original SetVehicleOnGround still places the supplied source position/heading
on a normal terrain miss (`80213AE4`, `80213D84`), then returns false. Original
SetNISPosition still records the matrix and zeros velocities in that case. The
outer AnimatedCars consumer resets its counter to0 and retries first pose next
time. Reset callbacks therefore return-1 for native execution failure,0 for
original false with its valid fallback body, and1 for original true. Both0/1
commit. No ground height is invented, and a logical false alone does not freeze
all scene clocks.

Later poses replace body X/Z while retaining live body Y. Linear X/Z velocity
comes from successive incoming translations divided by delta; Y velocity stays
physical. Angular Y velocity uses the original quantized yaw difference. The
original small-delta branch and pitch/roll constraints against the live body
matrix are preserved. Constructor constraint default is60 degrees
(`80252288`); SetConstraintAngle (`802694EC`) clamps to0..80. Single-precision
and FMA ordering, including the asymmetric paired-single cross product, match
the original method.

The independent spline suspension task must still advance vertical physics.
No flat terrain, visual offset or invented settling spring substitutes for it.
Each actor needs its actual physical body/context and actual reset provider.
`mw_nis_vehicle_render` uses the existing verified body-render consumer and the
car's real BND ROOT model-origin conversion. Its distinct body/source and
model/source matrices never substitute raw animation or ground+5 for chassis.

## Registry and camera

`mw_opening_cinema_bind_vehicles` receives actual ordered VEHICLE_RACERS and
police registry interfaces, rejects duplicate actors/body contexts, and resolves
LOCALplayer by identity. It does not assume Car1 is the player or sort source
opponent keys. Binding begins a fresh source first-pose counter. Unregistered
slots remain absent.

`mw_opening_cinema_apply_vehicles` performs actual rigorous queries at each Bond
point, consumes per-actor requests and produces corrected model matrices. All
bodies, consumer histories and resolved poses commit together; late failure
leaves committed actors intact. Reset callbacks may mutate only staged state.
Scratch is allocated once during cinematic open; apply has no allocation/file
access and avoids a large per-frame3DS stack allocation.

`mw_opening_cinema_bound_camera` queries the actual bound LOCALplayer interface
after application. Its provider supplies the source IPlayer-equivalent
camera/ICEAnchor matrix. Model-origin correction is not silently substituted
for the camera anchor. Original track choice at begin still requires the actual
current player subject.

## Validation

`tools/nis_vehicle_consumer_reference.py` executes the entire unchanged
SetNISPosition with explicit external body/reset fixtures.4,096 subsequent-pose
cases plus32 first-pose cases execute8,959,927 original instructions and produce
zero float-bit mismatches in actual position, velocity, angular velocity,
constrained-orientation commands and retained NIS matrix. External terrain,
behavior resets and suspension tasks remain provider boundaries in this test.
Executable/captures stay private.

The32 first-pose calls include16 original Reset=false cases. Complete original
AnimatedCars_SetMainAndWheels execution additionally verifies return sequence
false/true/true produces first-pose flags1/1/0 and counters0/1/2.

`bash tools/test_nis_vehicle_consumer.sh CAMERA ACTORS ACTIONS` passes strict
warnings and ASan/UBSan over six original scenes,32 animated slots and192
physical-frame/local-player camera updates. LOCALplayer is deliberately slot2.
Tests cover ground+5 versus retained body height, model-origin conversion and
whole-registry rollback on a late query failure. These are host tests, not a
hardware frame-rate claim.

## Current application

Main now uses actual per-actor NBI/NBS/NVP/NDP/BND body profiles. The six needed
traffic profiles legitimately lack normal-racer induction and therefore never
receive fabricated NVR/engine data. All69 body profiles pass sanitizer loading
and original shared-global terrain placement/reset against the exact staged
world. The source69-profile body export remains private.

Special actor creation comes from original CAnimCandidateData chunk0x37070,
source scene lookup and `NISActivity::PrepareVehicles`. Four opening scenes
have no extra registry; IntroNisDD uses list8 and EndingNis03 list9, each with
eight specific source physical cars. These include distinct traffic models,
not eight generic cop models. `build_nis_vehicle_plan.py` also executes the
complete original PrepareVehicles for the six scenes (5,901 instructions),
checking physical keys, driver class5/style2 and actual hashed cop-slot
registration order. Vehicle factory/COM/registration and platform formatting
are explicit external service fixtures. The555-byte NVB1 export is private.

Main performs two-stage admission: first loads the genuine world using its
existing chase view, then resolves source body/reset/registry and initial
physics poses. Scene clocks remain zero until actual body admission succeeds.
Camera subject comes from bound LOCALplayer body, and draw resolves actual
actor identity to model/source output. Repeated special models share one GPU
mesh/texture allocation while keeping independent physical bodies.

The source-car list is consumed in explicit native registered creation order;
this is not proof that every original game session creates racers in that same
order. Original generic actor ownership, live spline vertical forces, and all
render/audio effect consumers remain distinct integration work. Main does not
claim the existing raw CARPX command dispatch alone implements those effects.
