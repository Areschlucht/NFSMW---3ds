# Reusing the Most Wanted decompilation

Assessment: 10 December 2026. Preserve the existing application, assets and saves.

Upstream: https://github.com/dbalatoni13/nfsmw at
`80993f35224c61d2f1b135beba76c6f8234c7940`.
It explicitly supports `GOWE69` (USA GameCube Rev 0). The project-wide code
badge reported 13.94% during this assessment; that is not a playable-content
percentage or a completeness claim for any individual subsystem.
Its README credits Brawltendo's earlier vehicle decompilation. The root license
is CC0; do not assume every bundled third-party dependency has that license.
The upstream checkout remains separate from the application repository.

## First comparison completed

`tools/compare_upstream_drivetrain.py` extracts and compiles the actual upstream
function bodies, without editing their arithmetic. Small interfaces supply
synthetic attributes/driver state. These are not the full original object model.
The checked functions are:

| Recovered upstream function | Current native implementation | Result |
| --- | --- | --- |
| `Physics::Info::Torque` | `mw_physics_engine_curve_raw` | 8,192 host cases, identical float bits |
| `EngineRacer::GetEngineTorque` | `mw_physics_transmission_output_torque_nm` | 8,192 host cases, identical float bits |
| `EngineRacer::GetBrakingTorque` | `mw_physics_transmission_engine_braking` | 8,192 host cases, identical float bits |

The comparison also uses upstream interpolation, clamp, lerp, unsigned-min and
foot-pound conversion helpers. The remote-driver enum is checked against the
upstream definition. Cases include RPM outside the engine range, differing
curve lengths, single-sample brake curves, out-of-range braking factors,
induction/NOS multipliers and all eight tested driver IDs. Values are synthetic;
this comparison does not require game assets.

The result is 24,576 comparisons, zero differences. The evidence JSON records
the upstream revision, source hashes and compiler settings. Upstream C++ is
compiled with host-native fused arithmetic enabled; the native C retains its
explicit float boundaries and `fmaf`. Results must be rechecked on a different
host/compiler. This is supplementary evidence: it does not replace comparison
against the GameCube instructions, validate every possible input, or establish
whole-car handling equivalence. Invalid-input behavior is intentionally outside
this comparison.

Run with a separately obtained upstream checkout:

```sh
python tools/compare_upstream_drivetrain.py \
  --upstream /path/to/nfsmw \
  --report /tmp/drivetrain-comparison.json
python tests/test_mw_transmission.py
```

No driving runtime change was necessary for these three functions. Replacing
them wholesale would not by itself improve the tested behavior.

The next gear/clutch state comparison and a GameCube-specific arithmetic
boundary are recorded in [upstream-shift-state-comparison.md](upstream-shift-state-comparison.md).
The explicit platform adapter is essential to interpreting those results.

## Integration order and remaining checks

| System | Upstream starting point | Native starting point | Next gate |
| --- | --- | --- | --- |
| Clutch, gear shifts, differential | `EngineRacer.cpp` | `mw_physics_transmission*.c` | Compare complete state transitions and emitted events, not just torque output |
| Tire contact, suspension, steering | `SuspensionRacer.cpp` | `mw_vehicle_dynamics.c`, `mw_physics_contact*.c`, `mw_original_player_input.c` | Compare shared four-wheel inputs, contact queries, time steps and wheel state |
| Drag, downforce, airborne behavior | `Chassis.cpp` | `mw_original_vehicle_mechanical.c`, `mw_chassis_tail.c` | Audit build-specific tweaks and callbacks against the USA executable |
| Full simulation task | `EngineRacer::OnTaskSimulate`, `SuspensionRacer::OnTaskSimulate` | `mw_vehicle_runtime.c`, `mw_driving_backend.c` | Replay identical input/contact sequences and compare body, engine and wheel state across multiple frames |
| Frontend and career | `Frontend/FEManager.cpp` and relevant frontend/gameplay classes | Existing career/frontend modules | Inventory dependencies, unimplemented branches and event ordering before importing code |

The inspected upstream chassis/suspension files contain explicit TODOs for
tweak values/usage, and the aerodynamics code labels one block as a speculative
reconstruction. The build configuration marks `zPhysics.cpp` and
`zPhysicsBehaviors.cpp` as `NonMatching`; that does not make every contained
function wrong, but it rules out treating the entire subsystem as verified.
Keep the USA executable as the authority for disputed branches and constants.

The practical approach is to reuse recovered implementations and interfaces
incrementally, retaining source provenance and equivalence evidence. Rendering,
audio, filesystem and threading still need 3DS platform adapters. Do not copy
the original-platform build wholesale into the dev build or replace working
runtime code solely because another source file exists.

## Current hardware issue stays separate

The 10 December executable update fixes a null secondary-texture binding that
caused the reported PC `00185AE4` data abort. The user subsequently reported
the non-crashing `MAP LOAD FAILED` UI message. That message masks several
failure paths; its cause has not been established. The comparison above does
not modify the executable, assets, save files, or installed map.
