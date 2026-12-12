# Source chase runtime integration

## December 2 integration check

The live ordinary-stage composition verifier passed 192 frames, 2,496 whole
channel states and 4,992 output float bit comparisons against unchanged source
instructions. This includes explicit look-back, gear-change, airborne and NOS
provider inputs. The private report is in source-camera-v2/runtime-verification.json.
World-query providers and constructor transitions remain outside this proof.
Driving now forwards held SELECT (all models) or ZL (New 3DS) to look_back;
START retains pause/menu ownership. Releasing either look-back key returns
through the same original camera channel sequence.

The source-bound chase path now uses `mw_drive_camera` for the ordinary numerical
sequence. It no longer applies the prototype eye/target springs, slip-angle yaw
exponential, velocity feed-forward or speed-based FOV formula. The unbound legacy
camera remains available to existing callers without source data. This is not a
complete 1:1 camera: real world queries, noise/clearance, owner flags and original
existing-camera construction transitions still require closure.

## Assets

`build_source_camera.py` resolves all seven original camerainfo references for
all92original ecar collections, including inherited police/traffic/shared-base
profiles. Previously it exported only BMW plus four starters; later cars could
fail binding and retain the prototype camera. All80current native catalog
models now have exact ecar bindings. These are visual ecar identities, not
physical pvehicle identities. The stager rejects any uncovered catalog model.
verify_source_camera_catalog.py compares1,288source profile/cache bindings
against original instructions; all pass. ASan/UBSan covers644car/mode bindings.
Unknown keys fail rather than borrowing BMW values. View-state arrays select
index `(view_state==3)`; only authored 176-byte tuning samples blend with speed.

NCP2 adds the original 257-entry uint16 atan table at 80415FE4 to NCP1's profiles
and fourteen tuning samples. The expanded packet is43,586bytes. Header48 is its byte offset and
header52 is257; bytes56..63 remain zero. Everything before48 retains NCP1's
layout. The reader accepts both versions, checks full shape, source digests,
CRC, finite profiles/tunings and monotonic table endpoints, and borrows immutable
asset bytes. No source table/profile assets are embedded in authored C. For an
old NCP1 asset the already verified mathematical table reconstruction is used
once during camera admission. Current private asset/manifest:
`/workspace/port-research/menu-reference/source-camera-v3/`.

## Actual pose and clock producers

The player's class is CDActionDrive, not spectator CDActionTrackCar. Its
AquireCar8006C318 obtains the vehicle WorldConn handle. Reference::Lock80309420
publishes the server body's matrix at+0, velocity at+40 and acceleration at+50.
CDActionDrive.Update8006CF74 copies that matrix, then passes it and the velocity
to CameraAnchor.Update at8006D474. The fourth argument is not consumed by the
original Anchor update.

WorldBodyConn.Update80309744 invokes bConvertFromBond8005D548 on the incoming
native body matrix. 80309760..80309780 converts the incoming velocity to
`(nativeZ,-nativeX,nativeY)`. There is no BND/model offset here. The live
`chase_step_source_body_live` entrypoint performs that conversion on the actual
native body and velocity; it does not reconstruct body pitch/roll or velocity
from the flat DriveState. Viewer output converts source `(X,Y,Z)` to `(X,Z,-Y)`
and subtracts the explicit viewer origin.

AdvanceWorldTime8020A128 calls Sim::GetTime802782FC, then8020A148 performs
`fmadds(time,4000,.5)` and8020A178 stores the truncating conversion in WorldTimer.
`mw_drive_camera_world_timer` reproduces this producer from the **last committed
float Sim time**. This closes its unit/conversion; the caller still owns when the
original world-update boundary occurs. It is not a rendered-frame count.

The camera's top_speed field comes from ITransmission::GetMaxSpeedometer80256910,
called through EngineRacer's interface slot+44 by8006C498. It must not be replaced
by a guessed highest-gear speed. Grounding comes from ISuspension's actual
GetNumWheelsOnGround slot+A4 at8006D188, tested greater than zero before writing
Anchor+C4. Generic contact count is not established as equivalent.

## Runtime order and explicit providers

After reset, bind the active ecar/mode with `chase_bind_source`. Rebinding an
already bound source camera preserves its persistent numerical channels. The
live body entrypoint takes `ChaseSourceProviders`: original WorldTimer, actual
GetMaxSpeedometer, collision damping/drift/cameraScale owner values, wheel-ground,
under-vehicle, NOS/gear/rear-view state, and the DutchAroundCar query result.
Nonpositive cameraScale has the original fallback1.

The entrypoint executes source Anchor update; authored speed-to-tuning blend;
nonlinear acceleration and five-entry average; previous cubic target updates;
SetDesired including source direction/vertical attenuation, speed hugging,
acceleration offsets and tilt; pre-world impact/gear/under-vehicle placement;
lens quantization; and the original look-at matrix. Source numerical ownership
stays in `MwDriveCamera`; old inspection fields mirror it. `camera.up` is in
viewer coordinates and `camera.source_view` is the original view matrix.

The first admission implements the constructor's explicit no-transition snap
policy using zeroed mode1 channels, source timestamp offsets and SetDesired
snap semantics. It does not claim recovery of the constructor's existing-camera
EyeCubicInit/LookCubicInit continuity branch. Nor does it claim the parent's
reset/mode/NIS policy matches original gameplay.

The compatibility `chase_step_source[_body]` functions supply baseline zero
query/owner flags, top_speed0 and a delta-accumulated adapter clock. Those values
are explicitly incomplete provider inputs. Production integration should use
the live entrypoint. A zero Dutch vector/false under-vehicle flag does not prove
that the actual original world queries are unnecessary. World topology/vehicle
clearance and noise remain after the verified pre-world placement/look-at stages.

## Verification

The existing `drive_camera_reference.py` checkpoint verifies14,602 original
stage cases/lookup entries, including whole channel/ring/impact state, placement,
lens, look-at and pose input numerics. This is a bounded offline PPC/hardware
model, not a console trace or whole-frame gameplay parity.

Additional `camera_recovery_placement_verify.py` evidence compares all65,536
whole-turn sine inputs, all32,768 perspective-domain integer FOV channel inputs,
700 six-float local placement targets and1,000 direction-space matrices. Those
isolated helper checks supplement the runtime module's broader stage evidence;
they do not establish the missing query/constructor/noise consumers.
`camera_recovery_clock_verify.py` compares1,009 actual clock-producer cases,
including source float rounding boundaries, against unchanged PPC windows.
Reports are private in `/workspace/port-research/camera-fidelity/`.

`tests/test_source_chase.c` passes strict host compilation and ASan/UBSan for all35
bindings, old/new asset readers, drift/reverse, source lens quantization, actual
body/height/origin conversion, acceleration response, update-before-target delay,
NOS target, grounding timestamp, mode-state preservation, corrupt assets and
atomic invalid-provider rejection. Legacy chase tests pass. The source camera
modules also compile under strict ARMv6K pinned SDK flags. Whole native
application build, render-up integration and emulator QA are owned by the parent.
