# Opening-career integration handoff

## Latest delivery order — 2026-12-03

Later same-day instruction: the user now requests the current `.3dsx`
immediately. Deliver a clearly labeled development snapshot with matching
runtime files; the earlier hold on compiling/delivering this snapshot is
overridden. Earlier gameplay/visual work and the added day/night cycle remain
pending before a completed milestone release. The player projected-shadow
path is now connected and emulator-verified; see
`player-projected-shadow-runtime.md` for current scope and limits.

The user requests finishing the earlier gameplay, physics/camera, career,
cars/audio, menu and visual work first; then adding a day/night cycle; then
validating and producing the `.3dsx` delivery. Do not interpret the new feature
as permission to ship an unfinished release or replace the current devbuild.
A continuous day/night cycle is an added feature, distinct from the original
game's authored MIDDAY/SUNSET look selection. Do not invent original moon/night
parameters or describe a custom cycle as recovered original behavior.

Current visual status supersedes the older rendering notes below. The default
streamed application uses the recovered GPU treatment rather than the old RGB
tint, and actual visible-pixel checks now cover player ambient shadows in free
roam and the source-view menu/garage path. Source strip-color conversion,
LEQUAL-to-GEQUAL mapping and camera-centred sorting bias are integrated. The
free-roam ambient shadow is intentionally weaker than the source frontend
branch. The separate collision-hull projected shadow and the full car material
renderer are still unfinished; neither visible ambient rendering nor numeric
material tests establish whole-game visual parity. Current details are in
`original-look-runtime-integration.md`, `player-ambient-shadow-renderer.md`,
and `original-ambient-shadow-gpu-state.md`.

The remaining sections retain historical integration findings and must not be
used as a current feature-completion checklist without checking current code.

## Goal and delivery boundary

User requests original-style two-screen menus, original movies/NIS, opening
career through buying the first car, street traffic/police/breakables, source
handling/camera and strong optimization. Deliver the new release ZIP after this
milestone is integrated and tested. Current executable is an INTERNAL integration
build, not a completed release or a1:1 port. Do not publish original assets.
All supplied archives survive privately; no new uploads are needed.

Root checkout /workspace/NFSMW---3ds branch work. Public backup worktree
/workspace/nfsmw-github-checkpoint-20261103 branch codex/v018-checkpoint-20261103.
Preserve public README from8254124; export root README as docs/DEVELOPMENT.md.
Never reset/recreate/publish the environment or overwrite user saves.

## Verified source recovery

Matching original private debug ELF lives at
/workspace/port-research/opening-story-services/original-debug.elf. All initialized
sections match supplied Speed.dol; DWARF1/symbol reader tools/mw_debug_info.py.
This is debug metadata, not recovered C++ source. Do not commit the ELF.

- Engine:4608original whole calls/1488continuations across six stock profiles,
  including induction and sabotage; NVRv2 sidecars staged. Source60Hz runtime
  bridge validates NVR/NDP/MMP/BND and refuses absent world/contact providers.
- Collision: original swept intersection1024cases; expanded wall contacts1024;
  geometry2048; vehicle modifier1024 plus earlier2048:zero numeric mismatches.
  Full ground constraints, material/events and source barrier-cache order remain.
- Camera:14602numeric cases/entries covering source placement/channel/desired,
  FOV and look-at. Constructor transitions, actual under-vehicle/Dutch providers,
  noise/topology/car clearance and final commit remain. Shipping chase adapter
  remains active; do not claim source camera is fully integrated.
- NIS: six real camera scenes,32actor slots,6451frames,211commands pass host
  sanitizer tests. True track selection, mode bindings, source clocks and poses
  are recovered. Temporary Bond ground+5 feeds SuspensionSpline, never render it
  directly. Root uses explicitly native player-first registry/raw pose preview;
  complete source actor binding/spline/effect consumers remain unfinished.
- Frontend: eighteen original static camera records and five garage placements
  recovered. See frontend-scene-placement.md; main currently uses native orbit
  presets until source camera/placement integration lands.

## Application integration now present

rockport_main compiles with SDK/JPEG and new career/movie/NIS/story/actor modules.
Original bottom touch icons, current car and garage selection, transactional
Alias-bound career saves/purchases, original movies, source NIS director/camera
and raw actor transforms are connected. Actors load once per event, share police
mesh, update at bounded30Hz through admitted collision/ground, render with
culling, and refuse rank before successful motion. Native AI is NOT original AI.

Mia call10 starts from source Width trigger and CallStarted only after actual PCM
submission; no fake muted success. Engine loss schedules source5s deadline and
requires actual blown transition. Special first/final stages cannot award normal
finish wins. Ordinary results request actual admitted opponent rank. Native
bicycle driving remains active pending original world/body pipeline. Final engine
loss currently disables native throttle through recovered story lifecycle.

Warm grade enabled permanently per latest user instruction, no toggle. This is
not yet an exact original shader pipeline. GPU meshes/movie/audio are freed
before C3D shutdown. Both LCDs now draw every frame; CPU HUD raster/texture upload
remain throttled to avoid the previous blank/flickering cached-bottom behavior.

## Private staging and testing

Reproducible tools/stage_opening_runtime.py creates
 dist/career-integration-install/3ds/nfsmw-rockport
with genuine native assets, movies/speech/NIS,12catalog cars plus rootBMW, physics,
scene platforms and activation snapshots. integration-assets.json lists hashes.
body.origin sidecars restore true art bbox centers for source NIS matrices.
No release ZIP is produced by staging. No executable or user/test Alias copied.

Internal build: bash tools/build_streamed_rockport.sh.
SDK Docker image already cached; use explicit unix:///var/run/docker.sock and
unset only inherited DOCKER_HOST/CONTEXT/TLS/TLS_VERIFY/CERT_PATH for each command.
Existing emulator container nfsmw-emulator-v2 is running with Xvfb:100.
Binary /state/data/azahar-emu/sdmc/3ds/nfsmw-rockport/nfsmw-rockport-streamed.3dsx.
Private staging copied there; existing Alias/career save preserved.
App log /tmp/nfsmw-career-emulator.log inside container. Desktop1024x768, top400x240
at312,192; bottom320x240 at352,432. KeyboardA=a/B=s/Start=m; touch needs held
mousedown~.2s. Current emulator DSP unavailable: video plays with labeled muted
fallback, but this does not validate actual audio or Mia call progression.

Root host checks: career five-stage flow/purchase/1024save corruptions pass;
opening actor bridge all5events/police/missingmodel/pause/failure gates pass;
NIS adapter full six-scene sanitizer check passes; free-roam600frames118.57m,
max1095runs41948triangles passes with staged exploration assets. SDK build passes.
Internal emulator reaches original-style menu and original opening movie.
Do not claim complete opening-through-purchase emulation or hardware FPS yet.

## Next concrete integration work

1. Finish emulator NIS→drive→actual race result progression and fixes; confirm
   bottom stability on transitions, not just initial menus. Capture real images.
2. Correct source FE camera/metre placement and garage/body independent rotations.
3. Complete actual world/body/contact phases and providers, then activate source
   runtime and full camera rather than feeding no-op/guessed callbacks.
4. Wire source NIS effect actions/spline/player registry and true media audio.
5. Integrate breakable damage/material/fragment lifecycle; bindings alone do not
   justify broad prop deletion. Finish player/civilian/cop body collisions.
6. Verify through first-car purchase, profile dense views, back up all authored
   changes, then package only validated runtime assets/new executable for release.


Latest HUD diagnostic: explicit opaque blend was also necessary after3D passes.
An internal NFS_CAPTURE_UI build saved the CPU canvas on admitted free-roam;
actual emulator bottom LCD crop matched75,480pixels exactly (no differingcolour
channels), excluding only changingFPS glyph area. Do not ship diagnostic dumps.
Optional debug capture writes ui-diagnostic.rgb565 only with NFS_CAPTURE_UI.
The main source now pauses NIS actor/scene clocks until a world frame is admitted.


## Latest frontend integration

The app now consumes ROOT frontend-scene.nfp for original metre camera positions,
banked up/FOV and independent garage/car rotations. Native screen-to-camera
mapping remains explicit; original animation/oscillation/switching is unfinished.
The stager also emits source-bound16B body.stance and32B wheels.frontend percar:
actual ecar TireOffsets radii/positions and FECompressions feed source body height
and perwheel localY translation in menu views only. BMWkey4e085fb3, sourceheight
0.0350000038743, compressions0.27each. These are rendering providers, not physics
TIRES substitutions. Eighteen camera/fiveplacement/2240bytecorruption sanitizer
checks pass; thirteen original stance fragments matchallbits. Latest SDK build
passes with frontend module and requiredstance loaders. Staging is853nativefiles,
524149089B; still no releaseZIP. Maininternalexecutable excludes NFS_CAPTURE_UI.
Original NIS clock now waits for admitted world. Recovery resets police trigger
sweep history. UIpreview test reflects permanentgrade and validmovieenum.


NFW1 additive compression was caught visually as wrong for the legacy fitted
BMW rig. Latest stager/runtime use NFW2(64B): actual four sourceXYZ wheel
positions including FECompressions, ecarkey, version2 and CRC. Renderer shifts
FROM each actual existing NWA artpivot TO source position, mapping axle/side
explicitly because old BMWrig iterates side-first. This avoids double-applying
compression and replaces provisional fitted placement in frontend only. NFW1 is
rejected; do not restore its additive translation. Current853assets524149505B.

## 2026-11-27 gameplay pass and delivery instruction

User now asks for more original story/race gameplay as well as faithful physics.
They requested a .3dsx ONLY AFTER the requested work is finished, then explicitly
rejected an interim build. Do not package a preview as if the complete game were
finished. Preserve the existing devbuild; no separate demo work.

Opening normal wins now persist POST_RACE (appended enum8; older phase numbers
unchanged) and pay once before showing the results. Continue acknowledges the
original FlowReadyForOutro boundary. Scripted partial/final outcomes still bypass
results. Resuming POST_RACE goes directly to results rather than restarting the
race. Native retry cannot rewind a recorded reward. Scripted timed transitions
now commit only after save succeeds. Original phase tests and ASan/UBSan pass.

Recovered original Countdown now drives source-countdown playable APIs and main:
4000Hz explicit pause-aware native clock,3/2/1/GO, one decrement per update rather
than catching up through a stall,6second GO display. Main locks motion by phase
and pauses race/countdown clock while map data are unavailable. Native HUD text
consumes the numeric state; original FE animations/countdown sound remain absent.
82course/1156gate tests and original4096Update/4096GetSeconds comparisons pass.

career-progression.ncp is a NEW required runtime input, generated privately from
original career-bin/engage data, never commit the game data. Main uses source
initial event availability for career-bin map markers AND nearest interaction
filtering; exploration-bin1 stays separate. Complete mutable career ledger,
actual challenge/bounty producers and rival/story unlock execution remain needed.
An unsupported hotspot no longer creates a stale race setup session. New data
must be staged and hashed before running the updated app.

Physics numeric jump stabilization is now recovered/compared4096calls across all
substantive branches. Transactional session integration and ground/world response
are continuing. Numeric components are not proof of full active source handling;
playable main still uses the previous driving backend until whole providers close.

### Completed integration checkpoint details

Private stage now contains NCP and NRO2 (seven events/nine source fixed actors):
opening five plus bin15 rival circuits DCB04C3E/5A736888, TonyHo/BL15/GTI.
Main uses source pack membership for loading/admitting/starting/ranking NPCs,
rather than tying these operations to the opening career flag. This enables
that existing native actor path for the two available rival circuit definitions
in exploration/quick events without unlocking their career markers. Ordinary
bin15 circuit/sprint/knockout have EMPTY original PresetRide: their actual random
opponent selector still must be recovered; no invented cars were exported.
NRO1 remains readable. All seven actual catalog/road paths pass host admission,
motion/rank and sanitizer guards. Native AI/grid/preset render remain partial.
Rejected actor loading now resets models and restores base world activation so
race-only arrow/collision groups cannot leak back into free roam. A failed base
restore blocks world simulation rather than presenting a stale race world.

Lap-knockout numeric rules are now recovered/compared:4096 complete original lap
notifications +4096 knockout calls,513requests, no mismatches. This is an ordered
plan from admitted completed-lap counters, not a guessed distance-based lastplace.
Original timer stops/finished-racer guard/recalculation commands are available.
Actual actor/event consumers, source parameter loader and application activation
still remain; the unsupported-race menu gate stays explicit.

Session now owns real heat/jump/Resolve/sleep consumers, not an opaque numeric
tail callback. Required source_owner supplies actual PVehicle task/cache outputs;
required tail_world supplies actual ground plane/interface/contact/collision
getters. Original CommonState transforms use nested Y/Z fused operations, fixed
in runtime and session, with4096 unchanged function comparisons. Signed and
absolute PVehicle speed are SEPARATE CACHED getters; source producer no longer
substitutes current body forward projection/magnitude. ContextInit does not admit
an unproduced speed-cache pair. Full owner scheduling and world remain gates.

Ground response now covers4096 original calls (stress plus all63bodyprofiles and
47surfaces): ordered48Bpackets, original friction/elasticity/moment scale,
first-reacting response/event. Actual ground packet generation, source sort and
position correction, full OBB/dynamic/world consumers still need integration.

Stage is private, hashed and preserves saves/executables. Source tests and SDK
object compilation do not establish full emulator/hardware playthrough. No new
.3dsx, release ZIP, emulator screenshot or complete-game claim accompanies this
checkpoint, per the user's no-interim-build instruction.
