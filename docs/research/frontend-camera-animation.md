# Original frontend camera animation in the current dev build

The former source-view path loaded original static poses but did not animate
between them. `mw_frontend_camera` now recovers the automatic orientation
transition from USA GameCube `SelectCarCameraMover::SetDesiredOrientation`
(`80078bc8..80078cec`), `FindBestAngleGoal` (`80078cec..80078d64`) and the
automatic state-update branch of `Update` (`80078288..800786fc`).

The original curve uses squared normalized time and a damped cosine. It is not
smoothstep or a constant exponential chase. The implementation preserves source
binary32 operation order, scalar FMA, separate look-at vector arithmetic,
one-revolution angle selection with strict ties, wrap handling, and completion
mode. Interrupting a transition starts from its currently committed orientation.
It uses the recovered original exponential and cosine helpers. It does not
snap the last frame to the nominal endpoint: the original evaluates its curve
at normalized time one and then freezes that computed pose.

`tools/build_frontend_camera.py` converts the 18 authored orbit, roll, FOV,
look-at, duration, damping and period records already present in the private
source-placement report. `frontend-camera.nfa` contains a 192-byte source-bound
header and 18 96-byte records (1920 bytes total). The runtime validates extent,
CRC, source identities, names, unique collection keys and numerical domains.
No executable instructions, replacement art or invented camera tuning is added.
The opening-runtime stager now generates this file alongside `frontend-scene.nfp`.

`rockport_main.c` steps the camera once per update, independently of render
passes. On garage entry it starts from the original entry record and requests
the corresponding final record with that record's timing. Subsequent changes
among known menu contexts request the original screen camera records. Leaving
the frontend ends its active state; reentry starts the garage entry sequence.
The old static source-view path remains available to older installations that
do not yet have the newly converted attributes. A present invalid pack reports
its filename instead of admitting invalid camera state. Existing bottom-screen
controls, saves, world data and static camera/placement formats are preserved.

## Verification

`tools/verify_frontend_camera.py` executes the unmodified original desired-state
function and automatic update, stopping before matrix/render consumers. All
324 ordered pairs of the 18 actual records run 110 updates, with mixed zero,
120 Hz, 60 Hz, 30 Hz and 100 ms steps. An additional 108 mid-transition changes
exercise interruption. All 35,640 committed states match the original bits,
including start/goal/current values, elapsed time and completion mode.
The tool also rejects 3847 truncated/corrupted/source-invalid/CRC-valid malformed
packs while preserving the previous open pack, plus invalid time steps.

Pose construction has its own original-executable comparison described in
`frontend-camera-pose.md`; exponential recovery is in `original-exp.md`.
Private reference reports and authored asset packs remain outside source Git.

## Remaining boundaries

This is the original automatic camera animation core integrated into the
existing controller. It does not establish a complete original menu lifecycle.
The prototype has pages without an original package/controller connection;
those retain their garage context. User-orbit, idle movement, all exact package
push/pop timing, effects and screen transition events still need recovery and
integration. Existing interactive garage car rotation remains prototype code.
The new FNG parser exposes the authored UI/script data but is not yet a renderer.
Neither these numerical checks nor emulator FPS establish New 3DS performance
or a fully faithful menu/game.
