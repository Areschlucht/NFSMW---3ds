# Original FEng responses, targets and script events

`mw_feng_messages.h/.c` reads the supplied original `PkgR`, `MsgR`, `Targ` and
script `EV` records. It provides allocation-free borrowed views and visitors;
it does not create queues, load another package, play sounds, mutate a renderer
or invent menu events. Keep source bytes immutable while views are in use.

`mw_feng_package_messages` and `mw_feng_object_messages` open package/object
response tables. `mw_feng_response_find` selects the original message hash.
`mw_feng_response_command` returns command ID, integer or borrowed string
parameter, destination word and an explicit action/condition/no-op/unsupported
classification. `mw_feng_response_visit` exposes all authored commands.

`mw_feng_response_dispatch` evaluates original nested IF/ELSE/ENDIF selection
using the caller's current-script callback, and visits selected actions only.
The caller applies each action and owns script existence checks; subsequent
conditions query that updated caller state. Unknown executed commands return
UNSUPPORTED. A visitor can stop; earlier callbacks are not rolled back.
All ordinary failed read/open calls preserve the output. Invalid input is
validated before a dispatch visitor runs.

`mw_feng_package_targets`, `mw_feng_targets_find` and `mw_feng_target_guid`
expose message-to-GUID lists in authored order. A package broadcast first
applies `PkgR`, then applies `MsgR` for each corresponding `Targ` GUID. The
caller resolves GUIDs against its package/object instances. All 10,343 target
GUIDs in the 99 unique supplied packages resolve to existing original objects.

## Record format and bounded behavior

Response tags use the original little-endian 16-bit ID/length headers:

* `Mi`: message ID, u32; `MC`: command count, u32.
* Each command starts with `Ri`: command ID, u32.
* `Ru` stores an integer parameter, or `Rs` stores an ASCII NUL-terminated
  package name. String command IDs are 512, 513, 514 and 516.
* `Rt` stores the destination word, u32.

The decoder requires declared counts to match, complete parameters/targets and
well-formed conditional nesting (up to 64 levels). It checks tag/chunk bounds,
duplicate scalar fields, string termination, scalar sizes and a 64 MiB/65,536
tag or item bound. Unsupported command IDs remain visible; malformed structure
is rejected. The supplied corpus fits these bounds without unsupported IDs.
Missing optional response/target/event chunks become valid empty views.

`Targ` begins with `Tc`, a u32 list count. Each `Mt` contains a u32 message ID
followed by u32 object GUIDs. `EV` contains 12-byte records: message ID,
destination and unsigned event time. Duplicate `EV`, partial records and
decreasing event times are rejected rather than executing ambiguous data.

## Dispatch semantics recovered from the original executable

The upstream reference is `80993f35224c61d2f1b135beba76c6f8234c7940`, especially
`FEPackageReader.cpp`, `FEMessageResponse.h`, `FEngine.cpp` and `FEPackage.cpp`.
Several recovered functions are UNSOLVED. Original USA GameCube DOL instructions
at `80187fe4..80188478` and `80185414..801854a4` settle two discrepancies:

* **Command 260 is a no-op.** The recovered source incorrectly transfers control
  to a child. Command 261 performs child/current-mask transfer; 262 uses all
  pads, 263 transfers to the parent/current-mask and 264 parent/all pads.
* Command 514 pushes a package once for **each selected pad bit**, passing that
  single bit. The recovered source passes the full control mask in each call.

Caller-side actions corresponding to decoded IDs are:

| ID | Original effect |
| --- | --- |
| 0 | Find the named script on this object; if found, select it and reset time |
| 1 | Queue FEng message; retain special FC/FF targets, otherwise resolve GUID |
| 2 / 3 | Queue game / sound message |
| 256 | Set active button from parameter GUID, with original missing/zero behavior |
| 257 | Input processing enabled exactly when parameter equals 1 |
| 258 / 259 | Record / recall button, with parameter fallback |
| 260 | No-op |
| 261–264 | Child/current, child/all, parent/current, parent/all control transfer |
| 512 / 513 | Switch / push package using package control mask |
| 514 | Push package separately for selected pad bits |
| 515 / 516 | Pop package / push without control |
| 704–706 | Record package marker / switch to recalled marker / clear markers |
| 768 / 769 | IF current script equals / does not equal parameter |
| 1280 / 1281 | ELSE / ENDIF |

Original queue destination words mean zero=broadcast across packages,
`ffffffff`=game, `fffffffe`=all package-global responses,
`fffffffd`=origin package-global responses, `fffffffc`=origin package plus its
targeted objects, `fffffffb`=sound, and `fffffffa`=internal input messages.
These are queue meanings, not a universal interpretation of every raw field:
command 1 only preserves FC/FF directly and otherwise performs a GUID lookup.
A failed GUID lookup gives a null target, whose queue meaning is broadcast.
The visitor retains original words so the controller can reproduce this logic.

## Script events and player integration

`mw_feng_script_events` exposes an `MwFengEvents` view from a script. Individual
records are available through `mw_feng_event`. `mw_feng_events_visit` selects
events for the exact original `IssueScriptMessages` interval verified at
`8018a344..8018a560`: signed `to < from` produces none; otherwise compare
unsigned event times against `[from,to)`. When `to == script length`, include
that endpoint by adding one to the unsigned limit, matching the original word
behavior. All times are original **1,200 units per second**.

Event target handling differs from the general queue path. Target FF calls the
game notification synchronously. FC, FB and FA are queued. Zero broadcasts;
other words undergo GUID lookup. Event `1b3909aa` selects an active button for
zero or ordinary GUID targets. The player/controller must process the selected
events and queues before committing a tick when those effects matter. This
module neither advances a player nor silently consumes pending callbacks.

## Actual beginning menu behavior

The iconic title package is **`MW_LS_Splash.fng`**. `PressStart.fng` belongs to
quickrace controller/player selection and must not be used as a title proxy.
The original SplashScreen constructor is at `80159968..80159bc0`:

* If original widescreen mode is active, queue `CURRENT_GEN_WIDESCREEN`.
* Hide `HDGROUP` (hash `534cc377`, GUID `113297`) recursively.
* VideoMode 0 hides `ESRBicon` (`43d41f73`); that object is absent in this FNG.
* Show `LicenseBlurb` (`c4df3ff2`, group GUID `dc7ed`) recursively.
* Hide `startclick` / `mouseclick` hashes `13cf446d` / `8c0bd743`; neither is
  present in this FNG. Hide then show `mousebutton` (`4b98c4b9`, string `bd13`).
* Override mousebutton label to `9ba134fc`, **Licensed by Nintendo**; recursively
  override LicenseBlurb string descendants to `9b580a55`, **Press START**.
  The original setter clears the string's ignore-label flag (`Flags & 2`).

`PackageWasLoaded` initializes original scripts, updates at zero, invokes the
screen constructor, recursively hides PC-only objects (`Flags & 8`) and clears
their button role. It also transfers platform flag 4 to group descendants.
Visibility is not a request to discard all hidden-object scripts or events.

The Splash package responses are exactly:

| Message | Authored commands |
| --- | --- |
| `c6341ff6` | Enable input processing |
| `406415e3` (accept) | Notify game with accept; queue sound `7b6b89d7` |
| `b5af2461` (start) | Notify game with start; queue sound `7b6b89d7` |

There is no authored package INITCOMPLETE/ENTER/EXIT/ON/OFF response to invent.
The zero-duration INIT of object `dc73a` emits `c6341ff6` to target FC at time 0.
LicenseBlurb's INIT emits `35f8620b` (INITCOMPLETE) to target FF at 4800, then
chains to script `030009eb` (400 units), then ANIMATE `5a8e4ebe` (2400 units).
The screen's `bAllowContinue` starts false and becomes true through that actual
game callback. A hidden PC group also has an authored INITCOMPLETE event.

The visible full-screen image `dc9b3` uses the original texture named
`DEMO_SPLASH`; its name is not a reason to hide it. Separate leftover text
objects DEMO (`dc959`), unlocked 350Z (`dc8a3`), November (`dc890`) and online
notice (`dcc12`) already chain from INIT to original HIDE `0016a259`. Respect
those scripts rather than showing static editor strings or guessing omissions.

MainMenu's event-handler object `dd353` chains INIT to CALL `0013c37b` (600
units). At zero CALL emits `c05233ed` broadcast and `1265ece9` game
(INIT_STARTED, which updates the original garage camera). At 600 it emits
INITCOMPLETE `35f8620b` to game, `8cb81f09` broadcast to enable menu input, and
`c05233ec` broadcast for authored graphics behavior. MainMenu itself also has no
package INITCOMPLETE response. Its complete original tables and target lists
are retained in the private verification report.

## Existing English localization

Reuse `tools/race_display_text.language_entries` for the supplied original
English source at
`/workspace/attachments/7105c248-eeef-4074-b13e-03b151a4727e/english-textonly.bin`,
SHA256 `fda4935491869ddaa3eba335c3425aa9cbc8fcbd82a58a20f7334ecbbbd8fa4a`.
It has 4,464 sorted hash/string entries. Native conversion/lookup is provided
separately by `mw_feng_language.h/.c`; do not reinterpret non-ASCII bytes as
UTF-8 or replace missing labels. Original RenderString uses localized text unless
the object's ignore-label flag is set, then falls back to original UTF-16 `St`.

## Validation and limits

All 99 unique source hashes match the inventory. Native decoding matches
16,114 commands, 11,062 responses, 2,500 target lists, 10,343 target GUIDs and
2,213 events across 11,495 objects / 31,036 scripts. Seventy-three malformed or
truncated cases are rejected with preserved outputs. ASan/UBSan cover all
original objects/scripts plus exact-size allocated truncated synthetic headers.

The unchanged original DOL code matches **6,000 event interval/destination cases**
and **600 nested conditional dispatch cases** with zero mismatches. Original
branches, timing comparisons and target routing run unchanged; external
object/script lookups and platform effects are bounded mock providers. The
conditional-action oracle covers script selection, engine/game/sound posting,
input processing and no-op 260. Other platform effects remain caller work and
are not claimed as integrated or fully oracle-tested.

```sh
PYTHONPATH=/workspace/toolchains/python-deps python tools/verify_feng_messages.py \
  --packages /workspace/port-research/frontend-flow \
  --inventory /workspace/port-research/frontend-flow/inventory.json \
  --dol /workspace/attachments/b794d4be-69a9-4fd2-80cc-2be71047d056/Speed.dol \
  --report /workspace/port-research/frontend-fng-layout-20261212/message-validation.json
```

This verifies decoded records and bounded dispatch behavior. It does not
establish a complete menu/controller port, audio playback or a full UI renderer.
