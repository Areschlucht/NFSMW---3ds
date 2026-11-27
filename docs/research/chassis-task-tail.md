# Original suspension Physics-task tail

The native helpers in `mw_chassis_tail` implement bounded stages of the original
task. They do not constitute a complete driving implementation.

The original `SuspensionRacer::OnTaskSimulate` at `80247A2C` calls these stages in
this order after wheel parameter tuning:

1. `Chassis::DoAerodynamics` at `802455E0`.
2. `SuspensionRacer::DoDriveForces` at `8024A00C`.
3. `SuspensionRacer::DoWheelForces` at `8024A568`.
4. `Wheel::UpdateTime` at `8021C4B0`, wheels 0 through 3.
5. Clear chassis fields `+1B0` and `+1B4`.
6. `Tire::EndFrame` at `802460AC`, wheels 0 through 3. The original function
   is a `blr`, so it has no numeric state effect.
7. `Chassis::DoTireHeat` at `80244330`.
8. `SuspensionRacer::DoAerobatics` at `80247A0C`. This calls
   `Chassis::DoJumpStabilizer` at `80245960`, a substantive 1464-byte function.
9. `Chassis::DoSleep` at `802446F0`.
10. `Chassis::OnTaskSimulate` at `8024458C`, an original `blr`.

The jump stabilizer remains an explicit integration gap. An implementation that
only updates wheel timers, heat, and sleep must not claim the complete tail.
The session's mandatory `end_physics` provider must supply the missing actual
commands; it must not accept a dummy callback to activate source driving.

`mw_chassis_sleep_commands` accepts the original ComputeState snapshot: physical
body matrix, local linear/angular velocities, world angular velocity, speed,
controls, and common flags. These values predate wheel/body commands later in
the same task. Contact count and `HasHadCollision` are actual interface outputs.
Force and torque come from current accumulators at the call, after the preceding
wheel and jump-stabilizer commands. Do not reconstruct the earlier local vectors
from a body that those commands changed.

`mw_chassis_body_damp` implements original `RigidBody::Damp` at `80239698`:
multiply linear velocity, angular velocity, force, and torque by `1-argument`.
It does not change body flags/status or wake it. `mw_chassis_sleep_apply` applies
the ordered sleep commands atomically to trial body state and four wheel angular
speeds, reading current force/torque from that body. Result 1 applies Damp and
then clears wheel speeds; result 2 calls the original Resolve numeric consumer
and then copies the requested linear/angular velocities. The caller stages any
reported wake event until the complete simulation transaction commits.

Heat is a separate persistent chassis scalar. `mw_chassis_tire_heat` reads actual
source wheel longitudinal slips in index order. The session frame already owns
this scalar; a failed trial must not advance its committed value. Wheel timers
are updated once by the session, not again by a tail provider.

The checksum-pinned original executable comparison now runs 4096 complete
DoSleep calls, 4096 DoTireHeat calls, and 4096 RigidBody::Damp calls with zero
float-bit mismatches. Sleep branches 0/1/2 occur 1998/384/1714 times. The original
matrix operations and internal arithmetic run unchanged; external physical
getter outputs and final command interfaces are explicit reference boundaries.
The SetCOG comparison separately passes 4096 complete original calls across all
five previous contact counts. Reports remain private in the driving-engine
research directory. These results are component evidence, not whole-vehicle
trajectory parity or hardware measurements.
