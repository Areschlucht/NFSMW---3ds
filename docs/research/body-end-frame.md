# Original rigid-body end-frame drag and sleep

`mw_body_end_frame.[ch]` closes three original numeric consumers after the
world-contact phase. It does not replace full OnEndFrame, world collisions,
source contact counting, or Chassis::DoSleep (which is a separate later task).

The independent reference tool executes unchanged `RigidBody::DoDrag`
80234B28..80234EA4, `RigidBody::ShouldSleep`80238E1C..80238EB8 and
`RBVehicle::ShouldSleep`8023C278..8023C33C from the SHA-pinned original USA DOL.
The drag calls execute the original virtual local/world transforms and original
ResolveForce/ResolveTorque functions, including state/flag writes. Sleep's
external animation/object-collision/suspension getters have explicit supplied
boundary values; the actual vehicle contact getter adds body and wheel counts.
Original executable bytes, vtables, source specs and platform lookup data remain
private inputs, never runtime emulation or committed game code.

All three helpers compare against1,024 whole original calls each:3,072calls,
zero bit/boolean mismatches. Drag tests include randomized orientation matrices,
physical dimensions, coefficients, velocities/forces, flags and all three body
states. Sleep tests include strict equality at the velocity threshold and the
original `mDeadOnWheels==2` boundary. Evidence:
`/workspace/port-research/body-end-frame/verification.json`.

DoDrag first refuses the source asleep bit2. Flag0x800 selects angular drag;
flag0x20 selects linear drag. It uses the source physical constructor dimensions,
not the rendered mesh. Angular area component is
`4*dimension[i]*sqrt(dimension[j]^2+dimension[k]^2)`; linear area is
`4*dimension[i]^2`. In local coordinates the componentwise drag coefficient/area
is multiplied by local velocity and its original vector length, source density
1.225 and-0.5, with original operation order. Forces return to world coordinates.
Linear drag uses ResolveForce directly: resolving at a rounded reconstructed CG
would create a spurious torque and is deliberately avoided.

Base sleep is strictly
`fma(length(angularVelocity), sourceRadius, length(linearVelocity)) < SLEEP_VELOCITY`
and actual contact count must exceed2. Vehicle sleep is false when animating,
when HasHadObjectCollision is true, or when there are any suspension contacts
and `mDeadOnWheels<2`. Otherwise it invokes the base test with body plus suspension
contacts. The caller must supply these actual source fields and physical radius;
this helper does not invent a default grounded state or maintain the timer.

`MwVehicleBodySpec` provides actual source drag/angular-drag/sleep parameters.
`MwVehicleBodyInitialization` provides physical dimension/radius. Their numerical
constructor and source-bound exports are recovered separately. The world phase
owns force reset, gravity seeding, contact admission and final flag/state changes.

Reproduce numeric comparisons:

```
PYTHONPATH=tools:/workspace/toolchains/python-deps python tools/body_end_frame_reference.py --dol /path/Speed.dol --dolphin-reference /path/pinned-dolphin-reference --cases 1024 --output /tmp/body-end.json
```

The reference uses
our existing Gekko paired-single/square-root functional model and excludes
hardware FPSCR/subnormal/exception and rare binary64 rounding-tie behavior.
Strict C11 warnings-as-errors and native ASan/UBSan tests also pass. Those are
component comparisons, not proof the full playable driving controller is1:1.
