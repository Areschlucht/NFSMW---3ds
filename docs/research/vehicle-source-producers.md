# Original vehicle interface producers

`mw_vehicle_source` supplies the normal local human/GamePad runtime context.
It does not change the mechanical equations or calibrate handling by feel.
The owner keeps its actual settings, tunings, driver class/style, staging,
GameBreaker, launch, tire damage and optional interface outputs in
`MwVehicleSourceContext`. Changes to those gameplay systems must update that
context; the initialized values describe the constructor/default state only.
`LocalPlayer` starts with settingsIndex=-1; QuickGame::CreatePlayers802815EC
then binds its first player through SetSettings(0). This initializer represents
that normal setup, with settings present. PlayerSettings::Default8015F808
supplies Transmission=0 and Handling=1. The wheel device starts null;
the missing wheel interface selects GamePad0. Callers representing constructor
state before profile binding must clear settings_present.

The initialized context now supplies the actual original constructor's zero
`PVehicle.mSpeed` (+124), `mAbsSpeed` (+128), local velocity (+13C), slip angle
(+134) and simulated physics mode (+160). The checksum-pinned constructor
scalar window 80211E74..80211F30 independently matches these values. Input reverse and
coast braking read the signed cache through `GetSpeed` 8022E1E0. Engine/NOS
read the separate absolute cache through `GetAbsoluteSpeed` 8022E1D0; the
existing engine reference executes the actual Vehicle vtable
803F8728.slot138 to that getter. Neither producer substitutes a fresh body
velocity projection or magnitude. Missing/nonfinite caches still reject the call
without changing its output.

`PVehicle::UpdateLocalVelocities` 80214358 computes the signed cached speed
from the body's full 3D speed, negating it when the source engine forward
vector has a negative dot with velocity. It then updates the absolute cache.
This differs from longitudinal velocity during sideways slip or airborne
motion. `mw_vehicle_source_owner_tick` implements that numerical producer with
original nested-FMA local transforms, original lookup-angle arithmetic and
Gekko square-root ordering. The original inactive-mode branch retains prior
caches; missing rigid/collision interfaces clear them. Emulated-body mode 2
requires a different body/getter implementation and is explicitly rejected.

The cache timing is also recovered. `PhysicsObject::OnTask` 802177D0 invokes
the owner's virtual `OnTaskSimulate` at 8021781C before it traverses any active
behavior at 80217878. `PVehicle::OnTaskSimulate` 80214778 runs this cache producer
at 80214928 when physics mode is nonzero. Thus the session runs the native
owner cache stage after the SimStart world/body phase and before InputPlayer,
engine and suspension consumers. Its optional `source_owner` callback can
provide additional gameplay owner outputs; it is no longer an abstract required
success callback for cache arithmetic or scheduling.

`tools/vehicle_owner_cache_reference.py` compares 4096 actual source owner-cache
phases: 3069 complete updates, 441 missing-interface clears and 586 inactive
retentions, with zero float-bit mismatches. It executes the original ISimable,
IRigidBody and ICollisionBody vtables, source getters, matrix transform, speed,
dot product and angle routines. Another 62 original dispatches verify that
owner callbacks precede all admitted behaviors, including paused cases. The
constructor comparison covers its scalar initialization window, not every
resource/interface registration in the complete constructor. Evidence remains
private at `/workspace/port-research/driving-session/owner-cache-reference.json`.

This closes the normal full-body numerical cache stage. Modeling changes,
CheckOffWorld/rescue, other owner gameplay and emulated-body mode require their
own source systems; the cache comparison does not claim they are implemented.

The additional NVP1 sidecar resolves `pvehicle.chassis[level]` and carries the
original `FRONT_WEIGHT_BIAS` and `ROLL_CENTER`, with source hashes and CRC.
The remaining CG inputs already come from NVR1 physical/suspension data.
Generate it with `tools/build_vehicle_source.py`; physical/chassis keys must
match the existing runtime profile. The runtime reader pins both source hashes.

Recovered source mapping:

| Producer | Matching USA executable |
| --- | --- |
| Input deadzone, reverse/coast-brake call order, final handbrake brake override | InputPlayer::FetchInput 80242DD0 |
| Automatic reverse requests and gas/brake swap | InputPlayer::DoAutoReverse 80243998 |
| Coast braking | InputPlayer::DoAutoBraking 8024364C |
| Automatic setting and drag-style gate | InputPlayer::IsAutomaticShift 80243B4C |
| Gear request bounds, commit, flags and event fields | EngineRacer 8025617C |
| Dynamic local center of gravity | Chassis::SetCOG 80244E18 |
| Driver class, driver style, staging, NOS multiplier, optional drag boost | Chassis::ComputeState 80244F8C |
| GameBreaker, grip, drag/downforce scales and ride tuning | SuspensionRacer::OnTaskSimulate 80247A2C |
| Previous-frame burnout stage/scale used by differential distribution | SuspensionRacer::DoDriveForces 8024A00C |
| Maximum speed from final gear and redline | EngineRacer::GetMaxSpeedometer 80256910, Physics::Info::Speedometer 80224FF0 |

Important details: DriverClass is the engine's IVehicle slot B8; racing/drag
DriverStyle is the separate common C8 value. Missing IDragTransmission produces
common D4 = 1, not zero. Airborne SetCOG uses 50% longitudinal weight balance;
its vertical value uses the **larger** of front/rear adjusted ride heights.
Ride-height adjustment is Tunings.Value[3] in inches. The GamePad deadzone is
the original 0.05 global and snaps only values near zero and one.

Automatic reverse requests pass through the compared original gear commit
before the engine step; a successful request updates gear, clutch mode, delay,
committed and shift request, and yields an event. The resulting gear determines
the input swap. There is no direct velocity, heading or position manipulation.
Coast braking uses the original raw gas/brake, even after a reverse swap.

`tools/vehicle_source_input_verify.py` executes both complete original reverse
and coast-brake routines, supplying only the real external interface getter and
setter boundary. 4,096 deterministic cases match exact float bits, including
accepted/rejected reverse requests, forward/reverse directions and threshold
values. Input deadzone and the caller's final handbrake override lie outside
those two routine comparisons. SetCOG is independently checked by the chassis
tail reference tool. The max-speed helper follows the recovered instructions;
nonempty speed limiters remain explicitly unsupported by the whole backend.

This module supplies normal input/interface consumers with explicit source
owner-cache readiness; it alone does not prove whole-game handling parity.
Ground surface resolution, world collision, task
tails, body state and gameplay events must remain original and be checked by the
whole-frame reference. Forced-stop/destroyed control replacement in ComputeState
and optional non-normal interfaces require their actual external producers.
