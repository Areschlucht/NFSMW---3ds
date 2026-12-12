# Original frontend work, 12 December 2026

Current direction is in `/PROJECT-DIRECTION.md`: original USA GameCube game
first, only supplied original assets, enough performance for playable 25–30 FPS
with New 3DS clock/L2 enabled, heavy optimization afterward, dual-screen
redesign afterward. Do not start a different demo or invent replacement art.
Keep the current controls working until their original replacement is usable.

## Actually integrated into the game

Source checkpoint `f62d78e` integrates the original automatic frontend camera
animation into `source_rockport/rockport_main.c`. Static pose cuts are replaced
by original entry/final animation and transitions among the currently mapped
menu contexts. Timing, damping, periods, angle selection and pose construction
come from the original attributes/executable. Exact original package lifecycle,
all menu context selection and user/idle orbit are not complete; see
`frontend-camera-policy.md` and `frontend-camera-animation.md`.

The private opening-runtime staging tree now includes `frontend-camera.nfa`:
1920 bytes, SHA256
`40a2d510196bf4bed882cae045b4626ac4d95635f5ddd155d483f983162121b9`.
Regenerate it through `tools/stage_opening_runtime.py` or
`tools/build_frontend_camera.py` using the existing source-placement report.
Older installations lacking this optional file retain their static source poses.

SDK builds:

- `/workspace/NFSMW---3ds/nfsmw-frontend-camera-work-20261212.3dsx`
- `/workspace/NFSMW---3ds/nfsmw-frontend-ui-work-20261212.3dsx`

The first has SHA256
`2c33b41b484c08b54163f5217be43c26c56fd842f4a42a47ae71a3d28a053375`.
The second has SHA256
`501cd48d3a98f74b33d61bc216d92432c884cef96ff364367118ceb3488a9366`.
It also compiles the new UI building blocks and requests libctru's New 3DS
performance mode at startup; unused UI functions are discarded by the linker.
The new original UI renderer/controller is **not wired**.
The pinned SDK's `osSetSpeedupEnable(true)` requests PTMSYSM CPU configuration
3: high clock (804 MHz on New 3DS) and L2 cache. Its void wrapper handles service
initialization failure and ignores configuration errors. This is a supported
performance request, not hardware confirmation or a measured frame-rate result.
These are internal work builds, not a finished-game release or a new download.
Preserve the older release ELF files needed to diagnose hardware crashes.

The isolated Azahar profile at
`/workspace/toolchains/azahar/state/nfsmw-shop-qa-rsq3e9_3` visibly ran the garage
entry animation, main menu and Career transition, and loaded Explore Rockport.
Screenshots `frontend_camera_title.png`, `frontend_camera_title_settled.png`,
`frontend_camera_career_entry.png` and `frontend_camera_explore.png` are there.
Its UNLOCKQA alias/save is synthetic test data. These are emulator observations,
not confirmation of console performance or resolution of the user's map/save
faults. The existing private download server and latest delivered ZIP were not
replaced by this work.

## Original UI building blocks, ready for renderer integration

`include/mw_feng.h` gathers the native package, key, math, state, transform,
font and texture interfaces. Both Rockport build scripts compile their modules.
Each module's documentation describes its tested boundary; do not promote
individual numeric/data matches into a claim of complete menu equivalence.

- `frontend_fng_layout.py` decodes all 99 unique original FNGs. Private JSON:
  `/workspace/port-research/frontend-fng-layout-20261212`.
- `mw_feng_package` safely reads borrowed original packages, resources,
  objects, scripts, tracks and keys. These are views, not an event engine.
- `mw_feng_key` evaluates the original base-plus-delta keys. `mw_feng_math`
  supplies source-native quaternion math from a converted original lookup.
- `mw_feng_state` connects those views and evaluators to caller-owned native
  state. All 11,495 INIT states and 300 other selected script instants match
  original reader/wrapper execution with fully native math. It does not execute
  chains, events or controller/list callbacks. Failed later tracks roll back the
  complete published state rather than leaving a partially changed object.
- `mw_feng_transform` reproduces local/parent matrices and BGRA modulation.
- `mw_feng_font` preserves all 479 glyphs and 153 indexed kerning records in
  the three supplied fonts. Text layout, markup and localization remain separate.
- `mw_feng_resource` opens converted original textures; its GPU view is named
  `MwFengTexture`, distinct from the package's `MwFengResource` request.

Private texture banks:
`/workspace/port-research/feng-resources-20261212/all-original` (121 textures),
and `menu-original` (the three initial menus plus six original controller icons).
Full font metric packs:
`/workspace/port-research/feng-fonts-20261212/fonts`.
Original math lookup:
`/workspace/port-research/menu-reference/native-feng-math.nmt` (1736 bytes).
These assets are not in source Git or runtime staging yet. Do not invent missing
resources: the resource manifest's unresolved entries describe only the three
searched texture archives, not the entire supplied game.

## Details that prevent a false recreation

- `MW_LS_Splash.fng` is the actual title package. `PressStart.fng` is a
  quick-race controller/player-order screen.
- Original UI coordinates use 640×480 with center `(320,240)`. Do not reuse the
  prototype's invented rectangle positions as original layout data.
- `FEColor` is four signed **BGRA** words, not packed RGBA or float color.
- Original GameCube FEng time advances at **1200 units/second**. Recovered
  upstream source incorrectly suggests 1000; use the actual executable.
- The track offset reader and some interpolation expressions in recovered
  upstream C++ also differ from the executable. Use the verified native modules.
- Static SA state alone is not rendered state. Apply original INIT, script
  chains/events, controller changes, hierarchy, visibility and ordering.
- Resource request IDs are not texture hashes. The latter use the uppercase
  full filename stem hash; texture record names may be truncated.
- Original menu icons are assigned into dynamic placeholders by the original
  menu controller. Empty placeholders must not receive invented artwork.

Next connect the original script/event lifecycle and menu controllers to the
new state/data components, then render the authored object hierarchy using its
original fonts, textures, transforms, visibility, clipping and source blend
rules. Preserve physical-control access and existing saves. Compare connected
screens/transitions against the original before replacing prototype UI.

Continue source-only GitHub backups through
`/workspace/nfsmw-github-checkpoint-20261103`, branch
`codex/v018-checkpoint-20261103`. Preserve that checkout's user-edited README;
do not overwrite it with the canonical checkout's older README. Preserve all
private assets and unrelated untracked work. The original game and full handling
are still incomplete. Console map/alias failures still require exact diagnostics
or hardware confirmation; do not claim these emulator checks resolved them.
