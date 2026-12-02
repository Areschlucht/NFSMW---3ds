# Active whole-game completion work (2026-11-27)

## December 2 update (supersedes stale details below)

Current requested milestone: complete playable opening, working free-roam
safehouse/shop/race destinations, source starter cars and handling fidelity;
user requests a private3DSbuild AFTER that integration is finished. Do not label
the internal opening-integration-dev build as meeting that milestone.
Destination prompts now accept touch through the same main dispatch as UP;
input is gated by actual near-destination, no active race and loaded-map status.
This does not implement original3D marker emitters or parts-shop purchases.
Original static GIcon sign meshes are now drawn at source destinations, verified
in isolated emulator. Particles/scroll remain unfinished. See
destination-runtime-integration.md: Radius triggers are type3, NOT the new
type2sphere helper; preserve this distinction before changing proximity.
Original shop prices/unlock-bank numerical consumer is recovered separately;
source career command delivery/save/physical install still need integration.
Further shop work: AwardUnlockUpgrade source string/category/level dispatch
passes140full original bank comparisons. Numeric upgrade plan/blending helpers
pass1024plans+3072field comparisons; actual Attrib graph mutation and installed
profile export remain missing. New original-AI physics bridge stages accepted
gear changes and binds normalized source output once, with actual-profile
fixture; live strategy/task/current-road/occlusion owners still missing.
See parts-shop-prices.md, upgrade-profile-blending.md and
original-ai-physics-bridge.md. No live purchase or opening-chase completion claim.
Source starter runtime suite confirms all5beginning physical profiles move;
opening purchase/save tests cover all4starters. See opening-flow-integration-audit
and starter-car-runtime-audit. Live police/AI remains a critical opening blocker.

- Current source is intact on branch work. Public backups continue on
  codex/v018-checkpoint-20261103. Keep private assets and original-racer out
  of Git. The user requested and received a private November30 install ZIP;
  subsequent work is internal development, not a new release request.
- Source chase ordinary-stage composition passes192frames/4992output bits;
  SELECT or ZL held now drives original look-back. START pauses. Camera world
  obstruction, transition and noise providers still incomplete.
- Source camera packet expanded from5starter cars to all92original ecars;
  private source-camera-v3/camera.ncp retains NCP2 format,43,586bytes. Stager
  requires camera coverage for all80native catalog models. All1288original
  profile/cache comparisons and644car/mode host bindings pass. Source normal
  SuspensionRacer grounding provider is confirmed by128original cases, not
  changed. Camera transition helpers/gate are recovered and independently
  verified; prior CameraAI selection/velocity flow must still be connected.
  See camera-grounded-provider.md and camera-transition-source.md.
- CheckHitWorld native static identity path now passes1024actual WGrid/NWC
  queries/402hits with zero mismatches. An additional256masked cases/111hits
  pass. See raycast-geometry.md, verify_world_raycast_grid.py (--mask-suite
  selects masked cases). Dynamic/rotated collision domains remain unsupported.
- Original callers use distinct scalar and paired-single cross routines;
  do not merge their rounding order. WWorldPos segment helper uses mask0
  for triangles even when the outer admission/barrier manager has a mask.
- mw_pursuit_world_ray bridges actual sight callbacks to coherent caller-owned
  grid/lookup/scratch; no clear-ray fallback on error. Tests stage and roll back
  sight on failed world queries. Real police roster/update/spawn ownership and
  actual gameplay call sites are still incomplete.
- Career chain audit and drag-mode-source-boundaries.md identify original
  mode blockers. Do not admit drag/speedtrap as sprints or skip final pursuit.
  Next source work can recover actual EngineDragster shift/heat, drag input and
  road lane behavior from the documented DOL/ELF addresses.

User priorities: finish faithful working WHOLE gameplay first (physics/camera,
races/AI/police/career/story/cars/rewards/garage). Only necessary performance work
for roughly >15FPS now. Preferred later targets60FPSNew3DS/30FPSOld3DS, hardware
measurements required. No interim release ZIP/.3dsx delivery; internal QA builds
are authorized/being used. Existing devbuild only; unrelated original-racer stays
untracked/preserved. Never reset/recreate/publish environment or overwrite saves.

Root /workspace/NFSMW---3ds branchwork; last pre-current root070ffb5 / publicbackup
6dbe9e9 on codex/v018-checkpoint-20261103. Many NEW changes need checkpoint.
Backup checkout /workspace/nfsmw-github-checkpoint-20261103 is CURRENTLY DIRTY from
ROOT QA copies of canonical main/streamed_world/world_visibility/header only.
Do not reject/discard those: verify each matches canonical current source, export
new sourcecommit there and preserve publicREADME. No source archives/assets inGit.

## Root current tasks

- NIS MAP BUG: fixed bootstrapping (do not sample NIScamera until first actual
  world admitted), stream cinematic CAMERA region instead of parked player1km
  away, exclude NIS from frontend backdrop, use world sky clear during NIS.
- ActualGPU crash happened at4276draws/122095triangles: svcBreak14515C from
  GPUCMD_AddInternal13AB6C. OldstreamedC3D commandbuffer1MiB overflowed. Now4MiB.
- Major cinematic culling bug: stage_draws skipped ALL frustum tests if camera
  banked. Added world_frustum_up explicitup basis, bank/vertical meaningfultests;
  stage_draws culls ALL valid camera bases. New tests/test_world_visibility pass.
- Further sourceLOD bug: WSI authoredhashes were treatedasliveboundhandles even
  if no active model provider. Original docs tools/perf_lod.md proves nullchosen
  handle means skip. bound_slot_mask now tests actual provider lookup; no sibling
  fallback or missing/corrupt declaredasset swallowing. This is UNDER QA now.
- Before lastLODfix, NIS map DID render, then paused on absentliveprovider170b7a25
  XO_ROOFSTACKS_1B_JG_00 at camera(458.898,-72.908,2006.465), frame195objects437runs.
  Previous error191bb48c building wasmostlyoffscreen from absentbankedculling.
- Root NEW mw_race_frame.[ch] sorts real admitted player/NPC sweptgate fractions,
  source-roster ties, applies sourceKO beforelatercrossings, clocks allsurvivors,
  one OUTER frame transaction with stagedper-lapcommands, complete native rollback.
  tests/test_race_frame.[c,py] PASS including3lapwin/loss/ties/frozenclock/failure;
  ASan/UBSan also PASS. Native detector, notoriginalactor narrowphase.
- MainNPC/KOintegration is DONE by career_story_pass; rootowns careerprofile/save/
  frontend UI integration, render/NIS/streaming. Main now loads NRS/NAP/NKP and
  usesframehelper; sourceAI driving stilllegacy until PID/navprovidersfinish.
- CFILES tool build_rockport/streamed nowinclude knockout,frame,selection,potentials,
  ledger. Add profile/garage/rewards when main adopts them; keep tool dependencies.

## Runtime/private assets generated

All32original movies now converted andsource-pinned in career-movies/native-v1
(643523828B); includedall15Blacklistintros/tutorials/storymissingclips. All16source
career-world plans exported with NEW tools/build_career_worlds.py to
/workspace/port-research/career-worlds/native-v1; bin15byteidenticalpreviousverified.
Rootstager adds career-worlds tree +NKP/NRS, but STILL NEEDS updateNRO3/NAP2/NRP and
newsourcephysics63sidecars paths after agentprovides inputs.

- NRO3 allcareer: opening-opponents/native-career-v3/opening-opponents.nro,
  16600B97events229actors; mainloadermustallow128KiB (agentdid). Sourcepool selects
  34 actualRandomOpponent types from44sourceperformanceprofiles. Originalcache
  fullInit executed13.59Mops, selector303+seed264casespassed. Initialseed uses
  real low32platformtick+12345678 then originalwarmup, sharedseed retained.
- NRS opponent-performance/native-v1/opponent-performance.nrs 2543B.
- NAP2 ai-source/potentials-native-v2/ai-race-potentials.nap4880B,44profiles66skills.
- NKP race-knockout/knockout.nkp1728B20events.
- NRP career-rewards/native-v1/career-rewards.nrp11840B FINAL SHA
  c3129d089db3aa9e4b34491529c16d66a7cb448e2398adcb1949b8c17c40381c.
- All63stockNVR/NDP/MMP/BND roster-physics/native-v1; NBS63body-spec/native-v1.
  Stagerstilloldsubset, provideragentexportingNVP63/grid/NDS/appinputnames.

## Isolated emulator QA (DO NOT modify real profiles)

Existing container nfsmw-emulator-v2, Xvfb:108. Old unrelateddemo PID31 closed.
SDK builds run in backupcheckout toavoid concurrentagentedits; use pinnedSDK
via tools/build_streamed_rockport.sh. QA command TARGET=nfsmw-rockport-cinematic-qa
BUILD=build-cinematic-autoqa EXTRA_CFLAGS='-DNFS_STREAMED_WORLD -DNFS_QA_TRACE
-DNFS_QA_CINEMATIC -ffp-contract=off'. Diagnostic/macros NEVER release.
AllDocker calls unset DOCKER_HOST/CONTEXT/TLS/TLS_VERIFY/CERT_PATH andexplicit
--host=unix:///var/run/docker.sock.

QA profile JSON /tmp/nfsmw-current-qa.json host points
/workspace/toolchains/azahar/state/nfsmw-qa-070ffb5-tyxjfkc_, container/state/samename.
Assets are per-file symlinks into /project/dist/career-integration-install so
readonlydata shared, but aliases/career saved locallyisolated (AliasQAOPENING id1).
NativepublicAPI fixture created NCS INTRO_NIS by start+explicitmovieskip API; no
race results/rewards forged. PriorisolatedQA save copied qa-before-cinematic-fixture.
CurrentNCS may naturally advance intoRACING aftersuccessfulNIS; forrepeatfixture
use mw_career_start +mw_career_media_finished ->INTRO_NIS +mw_career_save native.
Existing NCSfiles writtenbycontainerroot: writehostnewtemporary thenreplace, not
truncateexistingroot-ownedfile. NEVERtouchactual /state/data/azahar-emu saves.

/tmp/nfsmw_qa_restart.py /abs/compiled.3dsx killsONLY currentisolatedQA emulator,
copiesinternalbinary,launcheswithisolatedXDGconfig/data/cache. /tmp/nfsmw_qa_capture.py
NAME savesactualXWD+PNG underprofile. Pillow cannotdecodeXWD; ImageMagickconvertworks.
KeymappingA=a B=s Start=m Up=t Down=g,hold.5s. Do NOT blindlysendkeysequencesduring
SDloading: inputgets missed. QA_CINEMATIC autoresumes preparedfixturewithoutUI.
Trace ROOTqa-cinematic.log isguardedQAonly; logs screens/phase/frame/blocked/camera/
objects/runs/triangles/modelprovider errors every500ms. Sourceerror string may
be stale successfulloadmessage, trust stats.result/detail andblocked.
Latest internalbinary includes LODlivehandlefilter. It iscurrentlyrunning QA;
/tmpcapture nis-live-handles-00..15 camefromitsstart. Inspectlatesttrace+capture.

OpenDSP AUDIO BREAKTHROUGH: BSD2opensource firmwarev1.3.1 downloaded andSHAverified
0039935e1f4dc4962d7331f557a88c110beea3144276de1a477d4dec71c7e500.
Private /workspace/toolchains/opendsp-v1.3.1 includeslicense/SHA. QA placedactual
component at isolatedsdmc:/3ds/dspfirm.cdc. NDSP nowLOADS/queues/advances genuine
PCM, movie no mutedfallback. Hostcubebsink unavailable (noactualaudiblesound);
NDSPHLE dispatch is real, no fakeCallStarted. Notyet integrateddistribution.

## Agent ownership and current status

All failedusage atonepoint; userauthorizedcontinue and rootresumedfive on27Nov.
They preserveworkingfiles, do NOT re-redo sourceexports/tests.
- physics_session_integration: realstaticworldprovider1500ticks25secs actualNWC/
  NVR/BND/NBS/NVP/NDS+NREglobalgroundspawn PASS+ASan (1487grounded,56.4m,13events,
  handbrakeslip19.87m/s,reverse+forward). Fixedrealoriginalsteeraveragecount34 vs
  capacity33 sentinel sourcezero-clock bug (1536originalcalls479count34cases).
  Completednormalowner cache stagesourceorder. Nowdriving_app asset/spawn/view/
  renderoffset/eventbridge (NEWfiles), NVP63+gridexport. Staticprovider rejects
  actualdynamics; needs eventualbatchSimStart allbodies->pairs->allOnEnd->behaviors.
- physics_world_resume: ground2D/globalquerycomplete (502actualmapfullphasecases;
  global512+512actualquerycases); now real5668BdualMoment.React/core +2652Bwrapper,
  realBNDpairproducer/RBGridorder. 16initialdualcorecaseexact;2048running. No fake
  pairinsideplayer-onlyendphase. New bodyobjectfiles/generator inprogress.
- physics_tail_resume: complete normalrace PIDgas4096/PIDsteering4096/reverse4096,
  constructor, full6538roadcurvebuild/position/derivatives/curvature. Actualracer
  DRIVER_RACER3 STYLE_RACING0. GetMaxSteering degrees/360, source0.125default,
  later45*TIRES.STEERING. Actual roadseek/Navprofile scheduler/path next. Source
  adaptivePID+asin fromraceagentverified4096updates/outputs4116asin, ARMsdkPASS.
- career_story_pass: NRO3/NRS/all97rosterhostadmissions +mainNPC/KOintegrationDONE.
  ComputePotentials4624originalcalls exact, NAP2ready. NoworiginalNISvehicle
  SetNISPosition fullconsumer/registry/retainedheight/sourcebody+renderbasis,
  sourceGround+5 NOT rawrenderpose; own mw_opening_cinema.c/NEWconsumer, notmain.
- career_unlocks_source: ledger/rewardscomplete. Now NEWgarage/profile exactowned
  25slots, Pinkfull139parts+7levels/filter flags, ONE22528B Alias-boundNPS envelope
  ownsledger+reward+wallet+garage/generation/PRNG. Headerstable; hosttestpurchase→
  3wins+repeat→authoritycounterfixtures→2Sonnybosses→fullpink/cash/confirm→reload
  PASS, SDK/sanitizer/guidepending. RootmustactualUI/saveintegrate, no newfilesupload.
  FreshnativeprofileSpecialFlags=1 sourceproof (Defaultclears,StartNewCareerOR1);
  bit10RAP30 onlysetatnewbin13, bit20firstsafehouse onlyafteractualbranch.
- race_gameplay_pass: knockout/adaptivePIDdone. Nowpursuitprogress NPMv2actual30types/
  55milestones39speedtraps12copprofiles21levels, copscore/bonus/pendingescapecommit.
  No fake1000bounty! Tier15goals15000 +trap4000=19000; trueCOPMIDSIZEdestroy250 etc
  suppliesremaining. PS_COOL_DOWN2 freezespursuitduration,bonustimercontinues;
  repbucket10seconds notone-minute; actualescape commits,pursuitbustclears.

## Next root work

1. VerifyNISlivehandlebank/cullingfix actualmapthroughwholecinematic andnatural
   transition withoutfreeze/overflow. Fixremainingactualsourcebindingissues.
2. Checkpoint ALL verifiedauthoredsource periodically; originalassets/private
   binaries/ELF/firmware NEVERGit. BackupREADMEalwayspreserved.
3. Adopt profile API into realcareer/free-roam events/rewards/autosave/ownedgarage
   UI, sourcecounterproducer andsource14movies/worldtiers. No fakeack ofmissing
   card/pink/pursuit/media. MainNPCsectionsnowstable, agentnoteditingthem.
4. Adopt realdriving_app+sourcebodymatrixrender afterworldadmission; finishdynamic
   pair/batchAIworld phases beforefull1:1handlingclaims. SourceAIactualnav/path
   stillnotcomplete; no forcedbasecontroller pretendingPID.
5. Preserve userpriority no intermediate release; do internalQA asneeded, whole
   gameplaycompletion first, broadoptimizationafter. No guaranteedHWfps.


## Continuation checkpoint (27 November, after0e6924f)

- Source checkpoint0e6924f is backed up on GitHub as0493105 on
  codex/v018-checkpoint-20261103. Later runtime integration remains in the
  canonical working tree until the next checkpoint.
- NIS map QA naturally reaches screen1/phase3 after screen7/phase2, blocked0.
  Private actual screenshot nis-live-handles-08.png shows source city+cars.
  The same isolated QA profile remains active; no real user save was changed.
- Runtime now selects career-worlds/career-binN.nws and race-state/binN/key.nws
  with explicit expected-bin validation, rather than hardcoded15.
- build_career_race_worlds.py exports16x102 native race snapshots including all
  20actual Knockout events. test_career_worlds.py passes native decoding and
  override rejection across1,632 snapshots, with246 legacy byte-identical files.
  prepare_race_setup now uses actual KO parameters instead of rejecting mode3
  before the setup menu.
- stage_opening_runtime.py selects NRO3/NAP2/NRP/NPM and actual newest v7car
  catalog (80models), all63source normal vehicle profiles and their NVP/NBS,
  source grid/surfaces, NDB1 vehicle bindings,32movies and all tier worlds/races.
- NIS body-only assets are in port-research/opening-nis/native-bodies-v1:
  69profiles (normal63 + actual6traffic referenced by source NIS vehicle plans).
  Traffic has no induction: no racer engine/induction was invented to load it.
  build_nis_body_assets.py exports NBI1/NBS/NVP/NDP/BND and body-bindings.ndb.
  NBI1 is160B: <4s7I> header(magic,1,160,CRC16:,physical,model,128,0),
  SHA slots32:64ATTR,64:96exact BNDpackage,96:128DOL;
  payload <f3f3h2x3h2x> mass,tensor.xyz,ROOT halfextents_mm,ROOTextra_mm.
  Stager checks every shared normal/NIS component is byte-identical.
- New opening-nis-vehicles.nvb and career-rivals.ncb mapping added to stager.
  Re-run staging after any new packets; do not give a release yet.
- Player main uses recovered mw_driving_app now, original source terrain/body
  and full render transform, rather than streamed_drive_step. Factory ownership
  resolves actual ecar physical key; upgraded full presets remain gated.
- NPS combined career/profile UI and pursuit speedtrap sidecar runtime are being
  integrated by owners. Root fixed duplicate pursuit include, wrong prototype
  source_player float array shadowing was fixed by physics agent.
- SDK compile is actively progressing; last known blockers were IN-PROGRESS
  NIS globals awaiting main integration, not a completed build. Do not claim
  current newplayer runtime emulator verification until it actually runs.
- Root corrected ARM uint32_t printf mismatch in mw_career_ledger_flow_asset.
- Performance upgrade research: do NOT pass presetride levels directly as
  RefSpec indexes. ApplyPreset80222A80(472B) loops7source partmaps and calls
  SetLevel with min(preset field, GetMaxLevel). SetLevel802235BC normalizes
  level/max then UpgradeInternal80223024 constructs PUPartNode80221E54.
  Endpoint arrays length3 use slots1,2; length2 uses0,1, followed by source
  field interpolation. BL2 SLR engine preset3 has actualmax1, not index3.
  No upgraded packets were written from the rejected initial exporter and the
  unfinished root exporter was removed. Need exact producer before activation.


## Emulator integration verification after a3f773c

- a3f773c is backed up publicly as84f574e. Later work still needs checkpoint.
- Actual player source physics verified in Azahar isolated QA: explicit START
  skip of QA-only intro,4secondsA throttle: car moved fromlocalX1360.337 to
  1420.370, HUD105km/h. Continued across actual graded road to1498.683 with
  sourceheight changes. NoARM unmapped access after stack correction.
- Root diagnosed real32KiB stack overflow: first unmappedwrite0x07FFE504,
  PC0014E42C=mw_world_grid_instances(mw_world_cache.c86). Removed local
  uint16 selected[16384] with no-allocation two-pass count/publish; ARM reported
  2272byte frame. Source256PPCcases/7531CIs/5510admissions all identical.
  Proof port-research/driving-session/stack-safe-world-cache-reference.json.
  Physics agent now adding persistent sortedIDlookup to avoid repeatedlinear
  candidate searches while retainingexactfirstmatchingindex+traversal order.
- NIS two-phase readiness fixed: enteringNIS onlyarms pending scene; world
  bootstraploadsfirst; actualbody/reset/bind happens afterward. No clock advance
  before valid execution. SourceBody.Reset normalmiss returnsfalsebut STILL
  commits suppliedpose/heading and zero velocities. That was wrongly discarded.
  Consumer now splits executionfailure(-1), sourcefalse(0), sourcetrue(1),
  commits actualfallbackstate, and retries firstpose untiloriginalcounterready.
  Full originalfirstresetfalse cases +outerretry counters verified by NISagent.
- New NIS complete naturaltransition VERIFIED after those fixes: trace
  screen7/phase2/nis1 advances actualshots ~1km fromrace start withrealmap,
  then screen1/phase3/blocked0/errorblank, playergroundedsourceheight.
  Privatebinary SHA faf72cff83b0af877391cedf45a713bcba2558bc16e78f6fb60f6455228565d4
  andmatchingELF archived in port-research/native-qa/<SHA>/internal-qa.*.
  Source snapshot includes pending changes beyonda3f773c; not a release.
- IsolatedQA hostroot unchanged nfsmw-qa-070ffb5-tyxjfkc_; captures:
  source-physics-throttle.png, source-nis-fallback-working.png,
  source-nis-completion-check.png. No realuser save changed.
- Debugger enabled ONLY isolatedqtconfig use_gdbstub=true port24689. Private
  /tmp/nfsmw-qa-gdb.py caninterrupt/queryregisters/detach via containerlocalTCP.
  It resumes ondetach. No sourceexternaldebugserver shipped.
- stage script now also includes31actualcollisionreactionNRX +NRBgoalbindings
  atphysics/reactions/ andcareer-series.nch. Private staged4214files1.382GB.
- Newlysource-recovered career-series module has277records/29source links and
  2216Lua/native comparisons, but actualruntimepending-activity ownership still
  needed; do NOT claim bosschain complete. NISverticalSpline stillmissing.
- New specializedchase_camera_fidelity agent recoveringremaining realplacement,
  FOV/cubic scheduler and sourceWorldConn pose; existing provisionalplacement
  not yet claimed original. Otheragents continueAI/nav/pursuit/bodybatch.
