# Original animated vehicle destination

`mw_nis_vehicle_consumer` implements the complete numeric method
`SuspensionSpline::SetNISPosition` at `80252E74..80253620`. Its input is the
original Bond animation matrix after the rigorous terrain query and ground+5
adjustment. This is a physics request, not the final rendered transform.

First pose requests actual vehicle reset with incoming translation and forward
row, records the incoming matrix and zeros linear/angular velocities. The reset
provider must perform actual vehicle placement and speed/behavior/suspension
resets with real ground data; arbitrary visual placement is insufficient.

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

`bash tools/test_nis_vehicle_consumer.sh CAMERA ACTORS ACTIONS` passes strict
warnings and ASan/UBSan over six original scenes,32 animated slots and192
physical-frame/local-player camera updates. LOCALplayer is deliberately slot2.
Tests cover ground+5 versus retained body height, model-origin conversion and
whole-registry rollback on a late query failure. These are host tests, not a
hardware frame-rate claim.
