# Active priority: original complete driving physics

The user explicitly says finish original driving physics before sound and other
features. Audio/roster work is paused and preserved. Do not imply that recovered
engine code, the native audio adapter, car imports, or isolated numerical parity
mean the currently playable planar driving controller is original handling.

## Current source-backed core

mw_vehicle_runtime composes original rigidbody, engine/automatic/induction,
mechanical aero, steering/assists, four-wheel forces and chassis accumulation.
mw_driving_backend owns source parameters/BND actor and fixed60Hz transactions.
They intentionally require actual world/producer callbacks and initialization.
The app still calls streamed_drive_step/drive_step until these complete.

NVRv2 source profiles63, including every represented player model, are private in
/workspace/port-research/roster-physics/native-v1. All63 reader/engine continuation
checks pass; this is not whole-car original trajectory parity. Matching original
DEBUG ELF /workspace/port-research/opening-story-services/original-debug.elf has
verified byteidentical initialized sections to Speed.dol; tools/mw_debug_info.py
reads source DWARF1/symbols. No original C++ source is available or claimed.

## Active ownership

- Root: integration, current runtime dispatch fixes, real-world harness, SDK/app
  activation only after actual callbacks are ready; source backups.
- physics_world_pipeline: original OnBeginFrame/integration/reset/gravity/
  OnEndFrame; source collider caches, walls/OBBs/contact response/events/materials.
- engine_audio_driver(retasked): ORIGINAL wheel query WWorldPos/Wheel::UpdatePosition,
  source cached triangle queries and actual SimSurface/material coefficients.
  The native visual audio tyre proxy is NOT used for this physics callback.
- physics_producers: original owner/settings/common-state/engine/input/assist/
  transmission distribution fields; InputPlayer reverse/brake/steering policies.
- physics_initialization: true constructor/PlaceObject/PlaceOnGround spawn/body
  flags/status/forces/quaternion/CG and physical collision padding/source settings.

## Source ordering and concrete corrections

OnBeginFrame80234A44 setsflag0x400. State2 skips BOTH PrimitivePrepare and
DoIntegration. State1 prepares then integrator clearsvelocity. Force and torque
clear afterintegration; state0 seeds gravity for nextinterval unlessflag2.
OnEndFrame8023487C updatescollider, clearsflag4, resolvesworldcontacts, drag/sleep,
andclears0x400. Current root fixes runtime's unconditionalintegrate forstate2;
worldagent guards backend's preparation too. Do not place force reset before
integration or erase previous-frame forces needed by the source scheduler.

Source normal fixedtick0.01666666753590107. Source Physics task follows SimStart,
so engine/suspension forces affect NEXT body integration. Driver input and source
world/controller time must pause with admission/simulation. Do not drop debt or
substitute direct position/yaw edits and call it source physics.

## Validation required before fidelity claims

Use original functions/reference calls plus actual NVR/BND/NWC surfaces, compare
complete sequential body/wheel/engine state under fixed inputs and normal source
settings. Cover acceleration, gear changes, reverse/braking, steering transitions,
handbrake/slip/traction, sloped/uneven surfaces, airborne/landing, impacts and
sleep/wake; preserve contact/material order. Component tests alone do not prove
whole-car1:1 driving. Then SDK/emulator smoke checks and performance profiling.
Source gaps remain explicit; no empty callback or guessed constant is a fix.

Audio and roster handoffs retain completed work under game-audio and all-native-
cars/v7:80converted+rootBMW81roadpackages/all38PlayerUsable, original53music
segments/5verifiedUIcues/Ginsu sourcegraincore. Do not continue audio features
until the driving priority is handled or the user changes it.

## 2026-11-27 resumed integration checkpoint

Continue the existing devbuild, never the unrelated original-racer demo.
Current app controller remains gated: no new playable physics release is claimed.

Added mw_driving_session owning trial/committed source owner/body/wheel/heat state,
mandatory real world/tail transactions, surface pointer rebinding and rollback.
Runtime/backend now require and forward after_physics_tick after source chassis
commands, before collision_end. Missing tails reject before admitting scheduler
work. Session composes input producers, wheel queries, body reset/gravity and
wheel timers. Complete world and remaining tail are still explicit providers.

Completed unchanged-original comparisons in this checkpoint:
- Wall response4096 calls/2058events; fixed fused operation order of event arm.
- Collider region/barriers1024 cases/1519admissions.
- Wheel world1104 queries,736 UpdatePosition prefixes,368 InitPosition prefixes,
  141sticky cases using100 actual CIs. Original attribute-registry identity
  lookup remains a supplied boundary.
- Spawn512 ground placements,126 constructors,252 resets,63body profiles.
- Renderer512 original pose windows/512 BND model offsets. Original output axes
  are native(z,-x,y), not viewer swap-XZ. No prototype ground offset.
- Chassis sleep4096, tire heat4096, body Damp4096, SetCOG4096.
These are component/boundary comparisons, not full sequential driving parity.

Host runtime/backend/session/wheel contract tests pass; runtime/backend also
pass ASan/UBSan. Source phase counters and rejected-provider tests do not stand
in for a complete source world implementation. Eleven new/changed physics
modules were checked with the actual 3DS ARMv6K compiler and strict warnings.

Required next: actual DoJumpStabilizer before DoSleep; complete world OBB/object,
ground constraints, dynamic pairs and owner collision event consumption; source
ordered world transactions using real caches; source wheel initialization at
spawn; complete trajectory harness; finally activate current app main and use
actual body pose/render-origin conversion. No silent/no-op callback closes gates.

Authored source/docs/tests are backed up separately from private game inputs.
The separate original-racer directory is preserved and excluded from this work.

### Later 2026-11-27 additions

User expanded priority to story/races alongside faithful physics. Jump stabilizer
numeric helper now matches4096 unchanged original calls, including gravity,
angular damping and both alignment-torque branches. mw_chassis_tail_apply composes
heat -> jump -> Resolve -> sleep atomically. Source owner/world provider integration
still must precede activation. Session owns clear of player collision channels
AFTER Wheel.UpdateTime and before heat/jump/sleep; redundant runtime-end clear
was removed so the source ordering is represented once.

### Final numeric-tail and source-owner handoff

mw_driving_session now requires source_owner for actual cached PVehicle speed
and owner task outputs, then tail_world for actual collision/ground getters.
It applies wheel timers -> clear collision channels -> heat/jump/Resolve/sleep,
with optional staged after_tail owner effects. Signed speed drives reverse/coast;
separate absolute cached speed drives engine input. No cache readiness is invented.
Original common-state transform uses nested Y/Zfmaf (not separate rounded XYsum),
now fixed in runtime and session and verified4096 original transforms.
Ground response4,096calls is recovered, but producer geometry/order/position
correction and complete OBB/dynamic phases are still missing. Main source driving
backend must remain gated until actual full world and owner scheduling close.
