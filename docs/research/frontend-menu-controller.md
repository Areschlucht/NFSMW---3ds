# Next original menu connection: MainMenu and Alias Manager

This continues `ORIGINAL-FRONTEND-HANDOFF.md`. The integrated title renderer
opens only `MW_LS_Splash.fng`; Start then enters the existing prototype
alias/main flow and releases its original title state. The next bounded
milestone is to open **MainMenu.fng in that same application**, apply its actual
controller content and allow its original entry/exit event flow to reach the
existing game pages. Keep the existing bottom controls/save behavior usable
until each corresponding original controller replaces them.

This document describes source-backed controller work, not a finished native
MainMenu/Alias implementation. `tools/frontend_menu_controller_reference.py`
executes original Setup and notification code with explicit mock providers and
emits the private actionable object/label/event report.

## Original boot path and current bridge

The original USA GameCube boot list is `MC_Bootup_GC.fng`, `LS_EAlogo.fng`,
`LS_PSA.fng`, `MW_LS_AttractFMV.fng`, `MW_LS_Splash.fng`, `MC_Main_GC.fng`,
then `MainMenu.fng`. Splash's Start callback advances this list after its real
INITCOMPLETE event. The current native title-to-prototype alias/main jump does
not implement `MC_Main_GC` memory-card tasks or that complete boot flow.

For a selected existing native alias, the Main controller bridge can use the
already loaded native profile and car while preserving original Main graphics,
menu content and entry/exit timing. It must not pretend that the GC memory-card
operation engine, complete profile format or all subsequent menus were ported.
Do not delete/truncate existing native aliases to fit a newly recovered UI.

## Exact original Main option contents

Original DOL defaults are `IsMemcardEnabled = 1`, developer MikeMannBuild = 0.
The original `UIMain::Setup` at `801184f8..80118848` supplies this order:

| Logical option | Original texture key | English label key | Label |
| --- | --- | --- | --- |
| 1 | `03704f3d` | `5815a2b5` | Career |
| 2 | `9a962438` | `cc8cb746` | Challenge Series |
| 3 | `4e6fbb02` | `54020a7a` | Quick Race |
| 4 | `b0c46023` | `1afd5be6` | My Cars |
| 5 | `6b303856` | `bcb18f38` | Alias Manager |
| 6 | `3058fe37` | `19a8c0af` | Options |

With memory cards disabled, omit Alias Manager. The developer branch has a
different four-option roster and unlock flag and is not the retail target.
All descriptions are key zero. Challenge starts with `ReactImmediately = true`;
the other five options do not. This flag controls the original profile check,
not an excuse to bypass its exit animation after eligibility succeeds.

`IconScroller` inserts two leading and two trailing `END_OF_SCROLLER` bookends,
texture `43b6310f`. Retail six-option Main therefore uses authored widgets
`option_1..option_10`; Career is **option_3**, not option_1. `option_11` is an
extra original off-screen placeholder. Do not equate logical index with authored
widget suffix or assign an icon to every dynamic placeholder indiscriminately.

## Authored objects and controller changes

All these are supplied FNG objects, not new layout rectangles:

| Object role/hash | MainMenu GUID | Alias Manager GUID |
| --- | --- | --- |
| OPTION_MASTER `b04669e3` | `dcdac` | `dcdac` |
| ICON_SCROLL_REGION `b39a7599` | `f0d9b` | `f0eac` |
| NAME_GROUP `fb80cdac` | `104ebb` | `110aaa` |
| PLAYERNAMEGROUP `b514e2d8` | `103ddd` | `110aad` |
| Alias string `eb406fec` | `103dde` | `110aae` |
| TITLE_GROUP `b71b576d` | `e453e` | `e453e` |
| Selected option title `5e7b09c9` | `ea563` | `ea563` |

The option widget GUID sequence starts `dd372`, `e45f4`, `e45f9`, `e45fe`,
`e4603`, `e4608`, `e460d`, `e4612`, `ec47f`, `e461c`, `e4621`. Its name hashes
are computed from complete uppercase `OPTION_1`, etc.; suffix 10 is not a
single-character increment of suffix 9. These are type-1 images with resource
index zero, the dynamic multi-texture request. Each node therefore needs an
independent original runtime texture Handle override; changing resource zero
globally would change all menu icons together.

`IconScrollerMenu` uses OPTION_MASTER, `option_`, ICON_SCROLL_REGION and width
350. The original constructor reads the center of **OPTION_MASTER and hides
that object**, then captures authored icon
sizes, assigns original image Handles, positions/scales/clips them using the
original scroller, selects the current button and updates the option label.
Apply original INIT before reading runtime geometry. The report's SA positions
are expressly raw editor state, not final on-screen coordinates. The native
scroller and image override helpers are separate work; do not replace them with
guessed spacing or resetting UVs when changing a Handle.

This corrects another recovered-source error: the C++ constructor says it
looks up `scroll_region`, but original `8017252c` saves r5/master into r29 and
`801725b4` moves it to r3 for the hash call at `8017262c`, before FindObject/GetCenter/
SetInvisible at `80172638`, `80172650`, `80172658`. The caller at `801735d0`
passes r5=`OPTION_MASTER` (original string `803e8758`), r6=`option_`,
r7=`ICON_SCROLL_REGION`. Main's source center is therefore `(136,157)`, not
the region's `(119,154)`. The scroll-region guide already chains INIT to HIDE.
Failing to hide the original master leaves a second car icon over the current
selection.

`FF_MouseObject` (`00020000`) is hit-testing metadata, not a blanket GameCube
hide rule. Original `cFEngGameInterface::RenderObject` at `801333f0` tests the
invisible flag; `cFEngRender::RenderObject` at `8016b968` tests PC-only bit8;
FEngine's `801875a0` traversal tests alpha/depth. None filters MouseObject.
`FEngHidePCObjects` at `80132e40` checks bit8 only. Do not hide all mouse-tagged
objects to work around one missed constructor call: authored arrow groups also
carry this flag and can be part of the controller-visible presentation.

Main Setup recursively sets TITLE_GROUP to label `b24aae58`, **main menu**.
RefreshHeader assigns the selected option's label to object `5e7b09c9`. The
requested shadow object `0dfb7a2e` is absent in both FNGs, so that original call
is a no-op. Name/stats groups are visible only with a loaded profile. The
original `FEPrintf` writes the alias into PLAYERNAMEGROUP descendants and sets
ignore-label bit 2; retaining literal editor text **little timmy** or letting
localization overwrite the supplied alias would be wrong.

Alias Manager's constructor calls `FEPrintf` on HEADERTEXT `42adb44c`, but this
object is absent in its actual FNG. Its title already has label `1b76f2ce`,
**alias manager**, on both authored title strings. Do not create a replacement
HEADERTEXT object or force an unrelated uppercase heading there.

## Entry, navigation and exit: actual events

Main's event handler GUID `dd353` has INIT chained to CALL `0013c37b` (600
original time units, half a second). CALL emits:

| Time | Destination | Message | Required handling |
| --- | --- | --- | --- |
| 0 | Broadcast | `c05233ed` | Authored graphics responses |
| 0 | Game | `1265ece9` | INIT_STARTED: original garage camera update with `force=false` |
| 600 | Game | `35f8620b` | INITCOMPLETE: allow icon fade; original autoload check |
| 600 | Broadcast | `8cb81f09` | PkgR enables input with command257/parameter1 |
| 600 | Broadcast | `c05233ec` | Authored graphics responses |

The current title-only adapter rejects most non-title game notifications and
sound commands. Those branches must be connected to the appropriate menu
controller/audio bridge before opening Main; silently ignoring every unknown
message would hide missing behavior. Command257 enables input exactly for
parameter1, not every nonzero parameter.

`IconScrollerMenu::NotificationMessage` at `801736a0` handles physical direction
messages: left `9120409e`, right `b5971bf1`, up `72619778`, down `911c0a4b`.
Main is horizontal, so left/right scroll and refresh labels. Up/down apply only
to a vertical instance. Respect input/greyed state and original edge behavior.

Original Accept is not a direct package switch. `FEngine::ProcessPadsForPackage`
first sends `0c407210` (BUTTON_PRESSED) to the current button's **MsgR** when
that response exists; otherwise it falls back to package PAD_ACCEPT. In Main,
button MsgR posts a game BUTTON_PRESSED retaining that object as the sender.
The controller checks that it is the current option, records the logical
selection, saves the pending press and disables option input. For an ordinary
option it queues package message `587c018b` (LEAVE_SCREEN).

That message reaches authored object `1109fa`, selecting script `02a07bce`
(600 units). At 600 its EV emits game `e1fde1d1` (EXITCOMPLETE) and package
`8cb81f09`. The source base controller invokes the pending option's React on
EXITCOMPLETE; only then does `UIMain` examine the resulting game mode and choose
its next package. EXIT_STARTED `84378bef` from relevant authored event-handler
scripts starts icon fade-out. Preserve the actual script/EV path rather than
substituting a fixed new timer or making every key press an immediate jump.

The forwarded game message `406415e3` (PAD_ACCEPT) and game event `998e9b00`
have no matching case in either the base IconScrollerMenu or UIMain handler.
They are known no-ops for these controllers, not fatal unknown notifications.
Four unchanged base-handler executions (null/non-null origins for both) make
no external calls and preserve the complete 0x170-byte synthetic controller
state; the original derived handler also takes its default path. PAD_BACK
`911ab364` differs: the base records the pending Back, stops option input and
records last button zero. UIMain does not switch packages for Back, and a later
EXITCOMPLETE must not treat it as a pending BUTTON_PRESSED action.

`UIMain::NotificationMessage`, `80118294..801184f8`, chooses the next package
only when the stored previous message is BUTTON_PRESSED:

| Source mode bit | Original destination |
| --- | --- |
| `1` career, `100` career manager, `4` quick race, `10` options | `MainMenu_Sub.fng` |
| `80` profile manager | `MC_ProfileManager.fng` |
| `2` challenge | `ChallengeSeries.fng` |
| `20` customize | `MyCarsManager.fng` |

Career selects career-manager mode when memory cards are enabled. Challenge's
immediate React checks loaded profile or cards-disabled state, sets challenge
mode, clears its immediate flag and reposts BUTTON_PRESSED to start the normal
exit path. Without a loaded profile it enters memory-card operation `10063`
from MainMenu to ChallengeSeries. The current native game-page bridge should
retain the selected action and wait for actual EXITCOMPLETE, then hand control
to existing Career/Quick/Options pages until their original controllers replace
them. Such a bridge is not a claim that those later original menus are complete.

On INITCOMPLETE, Main checks original MemoryCard.autoloadDone. If zero, it marks
it one and calls `MemcardEnter(NULL,NULL,0xf1,...)`; otherwise it does nothing
extra. Original boot normally passed through MC_Main_GC before Main. Profile
update message `7e998e5e` refreshes displayed profile data. PAD_BUTTON5
`c519bfc4` toggles game stats only with a loaded profile. DOL strings at
`803dfa28`/`803dfa38` are **GAMESTATS_LEAVE**/**GAMESTATS_APPEAR**; recovered
source misspells the first as GAMESATS_LEAVE. Use the original strings/messages.

## Alias Manager is an action menu, not the alias file list

`UIProfileManager::Setup`, `80137358..801374cc`, supplies four immediate options:

| Option | Texture key | Label key | Memory-card operation |
| --- | --- | --- | --- |
| Create New | `43798644` | `55423473` | `61` |
| Load | `2287e063` | `0018ecff` | `411`, success `3a2be557`, failure `8867412d` |
| Save | `228b7e32` | `001c8ace` | `2251` |
| Delete | `0d9035ce` | `56b00632` | `31` |

It constructs the Save option first but adds it third; copying allocation order
as visible menu order would be wrong. Save is greyed when no profile is loaded.
`Refresh` at `801371a8` shows/hides NAME_GROUP, writes the alias string, restores
the Save icon's source color and refreshes the selected option heading. Back
returns to MainMenu. INITCOMPLETE refreshes this state; `7e998e5e` refreshes the
current ride and displayed profile.

All four operations enter original `MC_Main_GC.fng` modally from the frontend
through `MemcardEnter` (`8013eb20`). Load/delete can push **MC_List.fng** after
the asynchronous card task enumerates files. The list has a separate
UIMemcardList/scrollerina controller, dynamic names/dates/status and selection
callbacks. Alias creation uses original keyboard/message state. Connecting the
action menu alone is not a complete file picker, keyboard, memory-card engine
or native save transaction implementation. Bridge these actions to existing
safe native alias/save operations while preserving original UI semantics;
do not replace or corrupt saves to emulate physical GameCube card layout.

## Required supplied textures not in the first conversion bank

These are already in original FRONTB; they need conversion, not new artwork:

| Original name | Texture key | Original size |
| --- | --- | --- |
| END_OF_SCROLLER | `43b6310f` | 32×32 |
| MAIN_ICON_CUSTOMIZE_CAR | `b0c46023` | 64×64 |
| MAIN_ICON_PROFILE_ADD | `43798644` | 64×64 |
| GENERIC_ICON_LOAD | `2287e063` | 64×64 |
| GENERIC_ICON_SAVE | `228b7e32` | 64×64 |
| MAIN_ICON_PROFILE_DELETE | `0d9035ce` | 64×64 |

These six were absent from the initial 121-texture bank because original
controller code requests them dynamically rather than through ordinary FNG
image requests. The DELETE record's name is truncated to MAIN_ICON_PROFILE_DELET;
use its complete original hash, not the truncated label. Preserve masks,
original UVs and image state through runtime Handle changes.

The earlier three-menu resource bank contains MAIN_ICON_CAR_SELECT, which is
OPTION_MASTER artwork, not UIMain's My Cars icon. The actual My Cars key is
`b0c46023` above; both source art and the original Setup instructions confirm
this. Quick Race, Challenge, Alias Manager and Options icons are in that earlier
menu bank but are also absent from the all-original 121-request-derived bank;
the stager must include the complete union needed by the connected controller.

## Focus has no implicit highlight-script fallback

Original `FEPackage::SetCurrentButton` at `8018acf4` queues unhighlight
`55d1e635` to the old object plus the sound destination, and highlight
`abc08912` to the new object plus sound, then stores the new current pointer.
`FEngSetButtonState` at `80132ac0` only toggles IgnoreButton `04000000`.

`FEngine::ProcessObjectMessage` at `80187eec..80187f8c` checks the special
type-4/type-6 list handlers, then calls `FEObject::FindResponse` (`801893c4`).
When no MsgR response exists, it returns at `80187f78`. There is no implicit
HIGHLIGHT `249db7b7` / UNHIGHLIGHT `7ab5521a` script selection. Main option_3
does not have focus MsgR responses, so its focus object notifications are
correct no-ops; original scroller/controller logic supplies its visible state.
Adding guessed highlight scripts would change the original behavior.

## Reproducible bounded evidence

`frontend_menu_controller_reference.py` executes unchanged original Setup
instructions for Main/Alias in **48 combinations** of memory-card/developer/
fade/last-selection state. The selected source icon/label order has zero
mismatches. It also executes original Main notification branches in **28 cases**
covering camera init, autoload state, exit destination priority and stats
toggles, with zero mismatches. Base notification, object construction, heap,
database/renderer effects and hashing are explicit mock providers; this does
not execute the complete original menu engine or claim a native controller.
The additional four base-handler no-op probes execute that original base body
directly instead of mocking it. The constructor argument selector is checked
against original disassembly and source-bound caller strings.

Private report:
`/workspace/port-research/frontend-fng-layout-20261212/menu-controller-reference.json`.
It includes original symbol addresses, captured calls, decoded package GUIDs,
raw SA records clearly labeled, entry/event records and supplied English labels.

```sh
PYTHONPATH=/workspace/toolchains/python-deps python tools/frontend_menu_controller_reference.py \
  --dol /workspace/attachments/b794d4be-69a9-4fd2-80cc-2be71047d056/Speed.dol \
  --elf /workspace/port-research/opening-story-services/original-debug.elf \
  --packages /workspace/port-research/frontend-flow \
  --inventory /workspace/port-research/frontend-flow/inventory.json \
  --english /workspace/attachments/7105c248-eeef-4074-b13e-03b151a4727e/english-textonly.bin \
  --output /workspace/port-research/frontend-fng-layout-20261212/menu-controller-reference.json
```
