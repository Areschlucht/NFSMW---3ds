# NIS vehicle integration handoff

The current streamed devbuild uses the source vehicle destination and real
body/model-origin render path. Root's emulator QA completed naturally from
screen7/career phase2 to screen1/phase3, with blocked0, blank error and no ARM
errors. The source player then entered grounded normal driving.

Private tested binary SHA256:
`faf72cff83b0af877391cedf45a713bcba2558bc16e78f6fb60f6455228565d4`.
The exact `.3dsx` and `.elf` are archived at
`/workspace/port-research/native-qa/<that SHA>/internal-qa.{3dsx,elf}`.
Root captured `source-nis-fallback-working.png`. No release, commit or publish
was performed by the child responsible for this pass.

## Implementation and ownership

- `mw_nis_vehicle_consumer.[ch]`: complete numeric original
  `SuspensionSpline::SetNISPosition80252E74..80253620`, actual body/model-origin
  render output, explicit cinematic actor binding and transactional application.
- `mw_nis_vehicle_body.[ch]`: lightweight NBI/NBS/NVP/NDP/BND loading and source
  body construction/ground placement, including traffic without any invented
  racer powertrain. Root exported/staged69 real profiles.
- `mw_nis_vehicle_plan.[ch]` and `build_nis_vehicle_plan.py`: actual scene
  special-car constructors. Four scenes have no extras; IntroNisDD uses source
  list8 and EndingNis03 list9. Each has eight specific original physical cars.
  Repeated models share GPU assets; each actor keeps separate body/consumer.
- `mw_opening_cinema` retains raw source/Bond outputs separately. Its bound
  vehicle APIs return corrected model matrices. Main draws by actual actor
  identity and asks the actual bound LOCALplayer body for its camera subject.
- Main NIS startup is deferred until the first renderer/collision world frame
  exists. Native execution failures hold initial admission. Source normal-miss
  fallback is valid execution and does not freeze scene clocks.

Root owns map streaming/world snapshots and all commits. The physics-session
agent owns `mw_driving_app` and its actual shared global query world. Cinematic
reset uses `mw_driving_app_placement_hooks(app, THIS actor's halfheight, ...)`;
its center/four-wheel queries share the correct temporary WWorldPos. Direct
NIS terrain queries use `mw_driving_app_ground_native(...,rigorous=true,...)`.
World collision activation changes must refresh an existing cinematic query
world even while the ordinary player remains spawn-pending.

## Critical normal-miss semantics

Original SetVehicleOnGround (`80213900`) sets r19=0 on center miss
(`80213AE4`) or wheel miss (`80213D84`), **still places its supplied fallback
position/heading**, resets behaviors and returns r19 (`80214050`). Original
SetNISPosition records the incoming matrix and zeros velocities even when that
return value is false. AnimatedCars_SetMainAndWheels then resets its counter to
zero for a first-pose retry.

Consequently `MwNisVehicleReset.reset` returns int: -1 native execution failure,
0 original reset=false with valid fallback body, 1 original reset=true. Both0
and1 commit. `consumer.has_position` represents original counter!=0, not whether
the retained matrix bytes exist. Reset=false keeps it false. Never restore the
old `&&pose.grounded` execution gate: that caused an infinite zero-clock NIS.
`mw_nis_vehicle_body_reset_result` exposes execution success separately from
`source_ready`; the strict ordinary `body_reset` wrapper remains separate.

The complete original outer method proves false/true/true results produce
first-pose flags1/1/0 and counters0/1/2. Native code matches this exactly.

## Source evidence and verification

Private original inputs:

- DOL: `/workspace/attachments/b794d4be-69a9-4fd2-80cc-2be71047d056/Speed.dol`.
- ATTRIBUTES: `/workspace/attachments/857a1856-1b3b-4be1-8a91-42f437324e6f/ATTRIBUTES.BIN`.
- Matching debug ELF: `/workspace/port-research/opening-story-services/original-debug.elf`.
- ROOT/candidate bundle: `/workspace/port-research/opening-nis/raw/0e1075eb.bin`.
- Body-only packets: `/workspace/port-research/opening-nis/native-bodies-v1`.
- NVB plan: `/workspace/port-research/opening-nis/native-vehicles-v1/opening-nis-vehicles.nvb`,
  555 bytes, SHA256`5f115f13a65b8511fc206cb47a9c4249e0a671d29ebae55e92809d19bfdcf78f`.

`nis_vehicle_consumer_reference.py` compares4,096 complete subsequent original
calls and32 first calls, including16 false reset results: zero float-bit
mismatches,8,959,927 original instructions. Its complete original outer-counter
retry test also passes. Captures live privately in
`opening-nis/nis-vehicle-consumer-reference.json`.

`build_nis_vehicle_plan.py` executes complete original PrepareVehicles for six
scenes,5,901 instructions, checking physical keys, driver class5/style2 and
hashed cop registration order. Scene-name hashes are bHash; registry names
`car1`/`cop1` use UCrc32/VLT stringhash32. Do not interchange them.

`tools/test_nis_vehicle_consumer.sh CAMERA ACTORS ACTIONS` passes strict warnings
and ASan/UBSan: six scenes,32 actors,192 updates, LOCALplayer deliberately slot2,
ground+5 versus body height, model origin, normal-miss retry and late-query
rollback. `verify_nis_vehicle_body.py --root STAGED_ROOT --world NWC
--activation NWS --output DIR --sanitize` passes all69 profiles using the real
source global terrain placement/reset plus explicit normal-miss fallback.

## Remaining source work; not claimed complete

1. **Independent NIS spline suspension vertical task.** Main currently supplies
   correctly initialized real body Y, retained by the recovered SetNISPosition.
   It does not run the distinct SuspensionSpline force/vertical integration.
   Do not substitute the normal-human SuspensionRacer tick, clamp to a guessed
   height, or render incoming ground+5 directly. Relevant original functions:
   constructor80251D70(2060 bytes), OnTaskSimulate80252768(816),
   DoWheelForces80253A5C(2900), Tire.BeginFrame80251BC0,
   Tire.UpdateFree80251BF8, Tire.UpdateLoaded80251C1C,
   NISCarTweaks80252BD0(676), Reset8025374C(384),
   DoSteering802538CC(400). Existing source Chassis.SetCOG/ComputeState,
   original wheel queries and rigid-body integration are reusable, with actual
   NIS-specific tire state and parameters still required.
2. **Actual CARPX effects/actor mode consumers.** Existing source event timing
   and command bytes are preserved, but main still passes NULL dispatch.
   `opening-nis/actor-director.json` lists ENISDetach/Reattach, Brakelock,
   Burnout, NeutralRev, Nitro, CarPitch/Roll/Shake, Lights, TimeOfDay, Rain,
   FakeFar and other commands. Do not claim those effects execute merely
   because events are decoded. ENISDetach targets actual IVehicle.SetAnimating
   false; Reattach targets true and calls ResetCarAnimCounter8004B7F0, optionally
   suspension reset. Recover EventDynamicData/system target identity and actual
   event-task scheduling before applying these to a guessed actor.
3. **Original registry creation ordering across all game flows.** Current main
   supplies explicit native creation order (controlled actor then constructed
   source opponents) and resolves player identity independently. The original
   EPlayRaceNIS iterates VEHICLE_RACERS; native order alone is not proof every
   original game session creates that list in the same order.
4. **Full live owner handoff/dynamic-body domain.** NIS body state has genuine
   per-actor source physical parameters; ordinary gameplay NPCs still use their
   native motion path. Complete original moving-body batch collision, actor
   mode ownership, and transition back to the ordinary source player must be
   handled explicitly rather than described as already1:1.

These remaining items are queued. Root requested this bounded integration pass
finish so an agent slot can move to actual career-series integration.
