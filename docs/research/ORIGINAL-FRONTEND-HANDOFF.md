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
These older builds predate original title-screen rendering; see the update below.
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
These assets remain outside source Git; the update below now stages them for
runtime use. Do not invent missing resources: the resource manifest's unresolved entries describe only the three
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

## Update: original title screen connected

`mw_frontend_original` now renders `MW_LS_Splash.fng` on the top display in the
existing dev build, using original object data, scripts/chains, response/event
tables, full fonts, English localization, image UVs and textures. It applies the
original Splash controller's visibility/label changes and the generic original
PC-object hide callback. It does not show the PC "CLICK to continue" prompt.
The original 4800-unit initialization event enables Start after four seconds.
After Start, the existing alias/main-menu flow remains in charge. Other menus
at that checkpoint still used the prototype renderer/controller; their full original flow, dynamic
icons, platform navigation and menu sounds remain unconnected.

The source 640x480 title canvas is fitted at half scale inside the wider top
display with black side padding. PICA V coordinates are adapted for the unchanged
top-to-bottom NFR pixels. Original copy/alpha/additive texture metadata is used,
including alpha cutoff40 for punch-through. Source raster color scale2 is
reproduced before texture modulation; GPU rounding/sampling are not bit-verified
against GameCube hardware. The original heap-dependent text-width quirk remains
explicit in the native font API; native allocation addresses are not claimed to
match GameCube allocations.

Important ordering correction: original sorting is stable ascending positive Z,
but `FEGameInterface::RenderObjectList` consumes the result **backward**. Actual
drawing is descending Z, and equal-Z ties reverse traversal order. The original
callback path is verified in `verify_feng_quad.py`. Sorting forward would draw
the opaque black background over the title. Do not reintroduce that mistake.

Current internal SDK build:
`/workspace/NFSMW---3ds/nfsmw-original-title-work-20261212.3dsx`, SHA256
`0edfc7f7397777ebc84670681dd04d69705ccd4d3333f75d929b8a5980cfbaa4`.
It loads optional staged assets under `frontend-original/`. Missing optional
assets retain the existing presentation; rejected playback/draw disables the
new title and records `frontend-load-error.txt`. Its CPU/GPU assets are freed
behind a GPU fence on leaving the title, before world loading. Frame diagnostics
are compiled out unless `NFS_QA_FENG` is explicitly defined.

Final emulator smoke check passed: Start leaves the original title, the existing
main menu opens, and Explore Rockport loads the world. Screenshots are in
`/workspace/toolchains/azahar/state/nfsmw-shop-qa-rsq3e9_3/`:
`original_title_final_candidate.png`, `original_title_final_main.png`, and
`original_title_final_world.png`. This is not hardware performance evidence.
The Citro3D texture binding contract test also passes.

New module verification reports cover native playback, message routing, text,
quads and English localization in the same private research directories. Source
docs `feng-player.md`, `feng-messages.md`, `feng-text.md`, `feng-quad.md` and
`feng-language.md` describe the exact checked boundaries. English conversion
preserves all4464labels, including123non-ASCII packed strings; it does not invent
labels or use UTF-8 as a substitute for the original histogram.

The opening-runtime stager now includes all99original packages,121converted
textures,3full font-metric packs, original quaternion lookup and English bank.
These remain private assets outside source Git. The private download server and
delivered release ZIP are unchanged; this is an internal integration build.

Next connect the other original controllers and dynamic menu icon/mask pipeline,
then native safehouse, career, alias and remaining UI flows. Preserve the current
controls and saves while replacing each presentation. Original clipping, special
materials, full sound/controller dispatch and all game behavior remain broader
work. Do not call this title-screen milestone a finished game or full menu port.

User also requests separate Old3DS/New3DS versions **after the full game**; this
is recorded in `PROJECT-DIRECTION.md`. Keep shared original gameplay/content and
defer the per-model configuration/quality split to that later phase.

Continue source-only GitHub backups through
`/workspace/nfsmw-github-checkpoint-20261103`, branch
`codex/v018-checkpoint-20261103`. Preserve that checkout's user-edited README;
do not overwrite it with the canonical checkout's older README. Preserve all
private assets and unrelated untracked work. The original game and full handling
are still incomplete. Console map/alias failures still require exact diagnostics
or hardware confirmation; do not claim these emulator checks resolved them.

## Update: original main menu and top-screen-only title/main

The current adapter also opens original `MainMenu.fng`, binds the original six
UIMain icons and four authored scroller bookend slots, and uses the original
selected-option labels, header override, source font metrics and animation.
Physical Left/Right moves without wrapping, including original edge behavior.
A goes through selected-object MsgR, synchronous NotifyGame, LEAVE_SCREEN and
the authored 600-unit exit script before EXITCOMPLETE hands the selection back
to the existing native Career/Challenge/Quick/My Cars/Alias/Options owners.
Those destination pages are not yet their complete original controllers/UI.

New modules: `mw_feng_image` (texture assignment and live image helpers),
`mw_feng_scroller` (original numeric poses/navigation/cubic/fade), and original
outer-string MaxWidth shrink in `mw_feng_text`. Their source docs and verifier
tools state the checked boundaries. The root adapter applies scroller poses
after playback. Full mutable base-key/cache updates made by original object
setters remain unported; helper numeric matches do not establish that parity.

Important binary correction: original IconScroller hashes its saved **master**
argument, reads that object's center and hides it. For these menus it is
`OPTION_MASTER`, not `ICON_SCROLL_REGION` as the recovered source says.
Using the latter visibly superimposes a template icon on the selected icon.
Do not introduce a blanket MouseObject render filter: that bit is hit testing.
See `frontend-menu-controller.md` for original addresses and verified probes.

Per the latest user request, the title and main menu now present a black bottom
display, through the existing GPU-owned double-buffer swap path, and disable
their hidden bottom-screen touch hitboxes. Physical controls remain active.
Other pages/HUD retain temporary bottom controls until their original top-screen
replacement is usable. This is removal of duplicate UI, not a new dual-screen
design. No additional artwork was made.

The stager now includes 132 original NFR resources: the original request bank
plus supplemental default-alpha, bookend and correct dynamic icons. My Cars
uses MAIN_ICON_CUSTOMIZE_CAR (`b0c46023`), not OPTION_MASTER's CAR_SELECT art.
The private supplemental conversion is under
`/workspace/port-research/feng-resources-20261212/default-original/resources`;
its complete manifest is `main-supplemental-manifest.json`. Original pixels,
dimensions, texture blend and alpha metadata are preserved.

Profile name text uses the original literal-string flag and authored display
capacity (`Sb=21`, at most20 ASCII bytes here); the actual native saved alias is
not truncated. Original overall/rap-sheet completion statistics are unbound,
so GAME STATS GROUP stays hidden instead of displaying authored placeholder
values. Original boot MC_Main_GC, Alias Manager actions, file picker and
MainMenu_Sub still need their own connected controller work. Original Main
selection/reentry persistence across all those controllers is not complete.

Main accept and left-navigation sounds use the existing corresponding source
clips. Right navigation, startup and exit selectors remain unbound/silent; a
left clip must not substitute for the unresolved original right sound. Title
Start still uses the existing bridge rather than full original sound dispatch.
Do not claim complete frontend audio or full original menu equivalence.

Current internal SDK build:
`/workspace/NFSMW---3ds/nfsmw-original-main-work-20261212.3dsx`, SHA256
`927e2f7b417d4e545e4a78e7da26cebc233699009c9e5006ede132c2a6918c79`.
The private download server and previously delivered release ZIP remain
unchanged. This is not a finished-game release.

Verification for this checkpoint: pinned SDK build passed; the configured host
suite passed224tests. Original-executable image, text, controller and scroller
comparisons are described in their individual docs. Read-only integration review
found and fixed the unresolved-right-sound substitution and a latent delayed-
scroller uninitialized-pose path. No hardware FPS/save/map-fault claim follows.

Latest isolated emulator smoke check visibly passed title -> Main -> Career,
return to Main, then Explore Rockport loaded the world. CPU-read pixel checks
confirmed the bottom320x240 region is fully black on title/Main/return-to-Main;
Career and the driving HUD regain their current controls. No new
`frontend-load-error.txt` was produced in that QA profile. Final screenshots:

- `original_title_top_only.png`
- `original_main_top_only_confirmed.png`
- `original_menu_child_controls_restored_confirmed.png`
- `original_main_return_top_only.png`
- `original_menu_world_loaded.png`

All are under the same isolated QA directory given above. Earlier scratch
captures may depict failed intermediate attempts or may have premature names;
use the final list as evidence. Actual 3DS performance remains unmeasured here.

## Update: Alias Manager connected

Original MC_ProfileManager now uses its four original icons and labels on the
same top-screen renderer. Its actions react immediately; Back follows the
original600-unit script then returns to Main with Alias Manager selected.
Save is grey/unselectable without an active native alias, and the original name
group is hidden in that case. Existing SD aliases and bound loaded NPS profiles
use their existing checked save functions. Do not equate this platform backend
with GameCube memory-card/save-format parity.

Main/Alias page changes open their new renderer before presenting the next
frame, preventing a one-frame duplicate bottom menu. A new menu cannot inherit
the previous page's pending selection or GPU texture pointers. Keyboard cancel
reopens the manager, and queued accept/back sounds drain before immediate close.
Load/Delete still use the temporary native picker and confirmation at this
checkpoint; original MC_List research is now ready separately.

Pinned SDK/internal artifact: nfsmw-original-alias-work-20261212.3dsx, SHA256
7c4bc34b90928b878be0529f2eb9d6175b8e579a64e9d6591a10f310b301deee.
The224hosttests pass. Isolated emulator checks passed Main->Alias, Save with
unchanged valid alias payload, Load->Alias, delayed Back->Main, confirmed removal
of the disposable UNLOCK QA alias, no-profile Save grey/skip, keyboard Escape
cancel, and creation/persistence of disposable ALIAS QA as monotonically issued
ID72. Screenshots original_alias_*.png in the same QA directory record these
operations. Actual console save/keyboard failure reports remain unresolved.

Synthetic QA aliases before mutation were preserved under
/workspace/port-research/native-qa/alias-manager-before-20261212; preserve that
fixture and restore it after the subsequent picker QA. No user save or original
asset was deleted. Full boot, original file picker/dialog flow and original
profile-driven vehicle refresh remain incomplete.

## Update: original MC_List picker connected

Load/Delete now display supplied MC_List.fng on the top display when native
aliases exist. The adapter binds the eight actual authored name/backing rows,
uses original HIGHLIGHT/UNHIGHLIGHT and marker events, and pages discrete,
nonwrapping selection through the native maximum16aliases. No second column
is synthesized: the source's optional data-column objects are absent in this
FNG. Same-visible-slot paging keeps its authored highlight loop running.

The original load/delete header keys,300-unit entry/Back scripts and monitor-
completion event EB29392A are connected. Native SD enumeration is already
complete when the page opens; completion selects the existing native alias
operation. Back returns to Alias Manager. The existing native delete
confirmation, empty/error messages, first-boot alias list and keyboard remain
platform/temporary flows. They are not a complete port of original memory-card
parent dialogs. Cancelling Delete currently reopens at row0.

The authored scrollbar uses its original backing, handle and arrow objects.
It hides when count<=8; otherwise its cached backing extent drives thumb size
and view-head position, preserving the original nested FMADD order. Original
SHOW/DIM scripts mark list endpoints. Scriptless handle position/size changes
are applied to live native state; source scripts contain only color tracks.
See frontend-memcard-list.md for exact source addresses and arithmetic.

Internal SDK artifact: nfsmw-original-alias-list-work-20261212.3dsx, SHA256
822b1f65b099dbea2c62654f53e7e80211c67010d8558b24056e0eca868a3722.
No release ZIP, download service or environment configuration was published.

Additional emulator evidence: a12-alias disposable fixture paged past row8
and loaded the tenth alias, persisted the correct selected ID266, then clamped
at the last alias and persisted ID268 after extra Down inputs. Load/Delete
headers, Back and delete cancellation passed. Final scrollbar top/end views
show proportionate thumb position and endpoint arrows. The restored single-
alias fixture hides the scrollbar, then Back->Main->Explore loaded Rockport.
Menu/picker bottom-screen regions are black; gameplay retains its existing HUD.
No new frontend error file was produced. Host224tests and the pinned SDK build
pass; this is emulator/source evidence, not console-performance confirmation.

Final useful screenshots in the existing QA directory:
original_alias_manager_first.png, original_alias_create_saved.png,
original_alias_empty_save_grey.png, original_alias_list_paged.png,
original_alias_list_loaded_tenth.png, original_alias_delete_picker.png,
original_alias_list_scrollbar_top.png, original_alias_list_scrollbar_end.png,
original_alias_list_single_no_scrollbar.png, original_alias_final_world.png.
The original UNLOCK QA primary fixture was restored byte-for-byte (SHA256
876a4497784b34c0b18b37cdbe52c89a1614d3c3820210157b1274a942c242c1).
Before/after synthetic fixtures remain in port-research/native-qa; no user save
or original asset was removed. Actual console alias/map failure reports still
need hardware confirmation. Original boot, full profile/ride refresh, complete
parent dialogs and other original menus/gameplay remain unfinished.

## Hardware-test delivery,12December2026

User requested the current build for their3DS. Delivered the exact emulator-
tested executable (SHA822b1f65b099dbea2c62654f53e7e80211c67010d8558b24056e0eca868a3722),
without SDK/runtime edits, via two verified private archives:

- dist/nfsmw-v0.18-dev-20261212-original-menus-install.zip:1112078212bytes,
  SHA256cb28ea7d55114003f7e33a2040f481a41a7ec495f6a75594a81555dffb75aca9.
  Full4606-member installer, exactly the4602manifest assets plus app/icon/info/notes.
- dist/nfsmw-v0.18-dev-20261212-original-menus-update.zip:2349521bytes,
  SHA256189026284b0d38e4ae7a20e17a68543ae772b088b89caba856aa5bb0b851413b.
  Requires full3December installation;237changed/new assets plus same app/icon.
  Update entries agree exactly with full installer. No saves/QA files included.

package_current_devbuild.py verifies every source and archive-entry digest.
Standalone executable also copied to dist/nfsmw-v0.18-dev-20261212-original-menus.3dsx.
Original matching ELF remains nfsmw-original-alias-list-work-20261212.elf.
Console stability is not yet confirmed; do not describe this delivery as a
stable/complete game or as resolving the earlier hardware failures.

Existing personal HTTP3000download page now serves current-update.zip and
current-install.zip routes. Runtime source is private-download-page/server-20261212.py
under port-research. New read-only container nfsmw-private-download-page-20261212
keeps all previous download routes; the old alias container is stopped/preserved
for rollback. No environment configuration was published. Entire update HTTP
payload SHA and full-install first/last HTTP206ranges were checked successfully.
The configured owner-only preview is temporary and depends on this environment.

## Single-file CIA builds

Run `bash tools/build_rockport_cia.sh` after staging the private runtime.
Use makerom 0.19.0, bannertool 1.2.3 and Pillow. Set NFSMW_RSF to a local
copy of https://raw.githubusercontent.com/astronautlevel2/Anemone3DS/master/meta/app.rsf
(SHA256 6a05895d8dcb266c0227b183de0e719306fde1f72ef52a5ead50386f8bbbf142).
Only the CIA in dist is for installation. The intermediate 3DSX lacks RomFS.
The development title ID is 000400000E7A3900. Keep it stable for updates.
Saves and diagnostics still live in sdmc:/3ds/nfsmw-rockport/.
The HOME Menu uses the supplied logo and a short engine sample.

The internal delete screen uses the original memory card locale bank.
The first choice cancels. The native operation waits until the button
animation finishes, though the original script sends its reply at time zero.

The CIA builder also needs the OpenDSP 1.3.1 release files opendsp.cdc and
LICENSE under ../toolchains/opendsp-v1.3.1 (override with NFSMW_OPENDSP).
The packager verifies the component hash and includes its BSD license.
When the SD component is missing or empty, the game provides the bundled
component to NDSP and retains the buffer across stream restarts. A nonempty
SD component keeps the standard libctru loading path. NFSMW_OUTPUT selects
a different CIA destination for testing.
