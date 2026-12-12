# Original fixed-slot Alias picker

`tools/frontend_memcard_list_reference.py` checks the supplied USA `MC_List.fng`
and executable identities and writes authored data to a private JSON report.
It verifies fixed slot bindings, highlight events, response targets, entry
events and eight original instruction words. It does not implement a picker
or prove complete memory-card fidelity.

Reference source is the recovered `nfsmw` checkout at
`80993f35224c61d2f1b135beba76c6f8234c7940`, principally
`Frontend/MenuScreens/MemCard/uiMemcardBase.cpp`, `uiMemcard.cpp`,
`MenuScreens/Common/feScrollerina.cpp` and
`Frontend/MemoryCard/MemoryCardCallbacks.cpp`. Original executable evidence
takes precedence where this recovered source differs.

## Layout and binding

The original package has 69 objects: 36 images, 15 strings and 18 groups.
There are no type-4 lists, type-6 code lists, button records or required
clones. Existing original image/string/group rendering can render this
picker. The authored tree, dimensions, coordinates, resources and animation
tracks remain in the private source/report; no replacement row geometry is
needed.

The constructor at `8013e340` creates exactly eight slots. Each binds the
uppercase name hashes below, hides the slot and adds it to `Scrollerina`.
The format strings are executable strings at `803e1f9c`, `803e1fac` and
`803e1fbc`; the loop stops after eight at `8013e530`.

| Binding | First-slot hash | Subsequent slots |
| --- | --- | --- |
| `option_name_1` string | `b2980ba8` | Add slot index minus one |
| `option_data_1` string | `9b483b01` | All eight are absent in this supplied package |
| `option_mouse_1` backing image | `d9df8590` | Add slot index minus one |

`Print` at `8017166c` shows the name/backing for populated slots and hides
unused slots. It binds datum string 1 through `FEPrintf("%s", name)` when
its localization hash is zero; the existing direct-string flag behavior
must bypass the authored placeholder localization hash. Datum string 2 is
the original directory item's `m_Data` string, not a synthesized progress
or timestamp field. Its FE object is absent here, so no extra text column
should be drawn. Overwrite all populated names and hide unused placeholders.

The constructor requests alias text object `eb406fec`, header `48d4fcae`
and object `47ff4e7c`; all three are absent in this particular package.
Those original calls are no-ops, not a reason to create new objects.
The present header `426c7b4d` receives localization `841c21af` (load) or
`e85326e2` (delete). In boot flow only, `b8a7c6cd` changes to `1a294dad`
(Cancel). Ordinary flow retains its authored Back localization.

## Entry, scrolling and selection

Original screen tick `c98356ba` populates once while `m_Initialized == 0`,
then writes 1. The recovered C++ condition incorrectly says `!= 0`.
Original `8013e808` compares zero and `8013e80c` branches away when nonzero.
The population call to missing object `47ff4e7c` is harmless. The actual
event handler `cd0dec7f` already chains INIT to CALL `0013c37b` automatically.
At source time 300 it broadcasts input enable `8cb81f09`, then emits game
INITCOMPLETE `35f8620b`. Time is 1,200 units per second: this is 0.25 seconds.
INITCOMPLETE selects/highlights the first slot and enables parent input
(`8013e790..8013e7dc`). Empty-list error handling belongs to the parent
memory-card flow; the original parent does not open this picker for an
ordinary empty load/delete list.

Up `72619778` and Down `911c0a4b` call `ScrollPrev`/`ScrollNext`.
`Scroll` (`80170f8c..801710c8`) is immediate and does not wrap: move the
selected datum, shift the view head by one when crossing a visible edge,
and rebind up to eight rows. It skips disabled data. At the ends it stays
selected and uses the original wrong-navigation sound. No new tween or
input delay is required.

Changing visible slots sets UNHIGHLIGHT `7ab5521a` on the old slot, then
HIGHLIGHT `249db7b7` on the new slot. `ScrollerSlot::SetScript` applies the
script to bound strings and backing when the script exists. The name's
authored highlight loops for 1,200 units and queues broadcast `001b20c2`
through `001b20c9` at time zero. Authored object `06745352` responds by
running that row's matching marker script. Dispatch these original events;
do not replace the authored highlight with a generated rectangle or tint.
When paging at the last visible slot, the selected *slot* is unchanged:
rebind its text without restarting its highlight. The backing has no
HIGHLIGHT script; original missing-script behavior applies.

## Accept and Back

Physical Accept `406415e3` package response queues the same game message,
then sound `7b6b89d7`. The controller disables card monitoring and waits;
it does not run a menu exit animation first. `SetMonitorDone` at
`8013ac18` checks that `MC_List.fng` is pushed (actual string `803e1e28`;
recovered C++ incorrectly calls it `MemCard.fng`) and queues completion
`eb29392a`. The list accepts this completion only when its immediately
previous game message was Accept. At `8013e99c..8013e9e8` it retrieves the
selected datum's first string and invokes the *parent* virtual `DoSelect`.
The recovered `m_pCreateNew->Act` expression is incorrect. The parent
`UIMemcardMain::DoSelect` copies the filename, requests original load task 5
or delete task 6, displays its checking-card text, and pops the list child.

Physical Back `911ab364` package response broadcasts `cb1aa27f` and
`97bdb465`, plays `480c9a58`, then disables input. The event handler runs
LEAVE `001335f0`, length 300: game EXIT_STARTED `84378bef` at zero; at 300,
input-enable broadcast, game Back `911ab364`, then EXITCOMPLETE `e1fde1d1`.
The controller's game Back queues cancellation `8867412d` to the parent
package, or boot cancellation `8d0cc9f9` to `MC_Main_GC.fng`. It does not
directly switch to MainMenu. Drain the frame's remaining queued events
before freeing/replacing the package.

## Native SD integration boundary

Keep the existing validated SD alias storage and transactions. Bind its
actual names to the original eight slots, retain a selected data index and
view head for more than eight names, and use the original entry/highlight/
Back scripts. Adapt the asynchronous monitor-completion boundary to native
SD readiness before invoking the existing load/delete operation. Native SD
storage is a platform adaptation, not a claim that GameCube memory-card
tasks or all corruption/confirmation/empty-list dialogs have been ported.
Do not delete an alias merely because Accept began: preserve the existing
confirmation and error paths until their original parent dialogs are wired.

The private report is reproducible with:

```text
python tools/frontend_memcard_list_reference.py --package <MC_List.fng> --dol <Speed.dol> --output <private-directory>/memcard-list-reference.json
```

The report contains all eight actual row objects, the authored marker and
event-handler scripts, complete package responses and binary proof words.
The tool rejects report paths inside the source repository.

## Original scrollbar follow-on

`Scrollerina::DrawScrollBar` calls
`FEScrollBar::Update(8, list_count, view_head_1based, selected_1based)` after
rebinding rows. The supplied package has these original widget bindings:

| Suffix after `Scrollbar_` | Hash | Type |
| --- | --- | --- |
| `Backing` | `688a1551` | Image |
| `Handle` | `3fbb7a4e` | Image |
| `Arrow_1` | `444969fd` | Group |
| `Arrow_2` | `444969fe` | Group |
| `Backing_End_1` | `ecd9afd7` | Absent |
| `Backing_End_2` | `ecd9afd8` | Absent |

These are siblings under the original scrollbar group. Keep that authored
parent transform. The constructor caches the backing's *local* top-left
and size, using `FEngGetTopLeft` and `FEngGetSize`: width 8, height 140,
top -85. The latter is image center -15 minus half-height 70. This cache
comes from the original backing, never the resized handle.
`FEngGetTopLeft` uses a rounded multiply followed by a rounded subtraction
(`80131100`, `80131104`), rather than a fused subtraction.

Original `Update` (`80177500..801775ac`) hides the four widget objects and
both optional backing ends when `list_count <= 8` or zero. Otherwise it
shows the backing/handle/arrows and updates the resized thumb. Show means
set visible and request SHOW `001ca7c0`; hide means set invisible and
request HIDE `0016a259`. A missing script remains a no-op; the supplied
handle has no SHOW/HIDE scripts, so its flag alone controls this visibility.
Group visibility recursively changes descendant visibility flags (Show
skips objects with PC flag 8); both operations mark dirty flags `02400000`.
The subsequent SHOW/HIDE script request applies only to the named target,
not recursively to its descendants. Original implementations are
`FEngSetVisible` at `80130c2c`, `FEngSetInvisible` at `80130bb8` and
`FEngSetScript` at `80130d10`.

For this vertical, resizable, ungrabbed widget,
`SetPosResized` (`801775b0..801777c8`) performs single-precision operations:

```text
thumb_height = (float(8) / float(list_count)) * cached_backing_height
segment = (cached_backing_height - thumb_height) / max(1, float(list_count) - float(8))
thumb_top = fma(float(view_head_1based) - 1, segment, cached_backing_top)
```

It sets handle height, then its local top-left Y (image center Y becomes
`fma(thumb_height, 0.5f, thumb_top)`). Original `fmadds` at `801776a0`
fuses the top-position multiply/add; `FEngSetTopLeft` at `801312ac` fuses
the second operation. Preserve this order: for zero-based view head `first`,
the result is `fmaf(thumb_height, .5f, fmaf(float(first), segment, top))`,
not the expression with the two nested operations exchanged. Division,
height multiplication and the subtractions leading to segment each round
separately to single precision. Preserve the handle's authored width, X and other axes.
There is no timer, eased travel or minimum-thumb clamp in this path. The
constructor's minimum-size field does not alter this original update.

Showing each arrow runs SHOW, restoring its authored opaque white state.
Then selected index 1 runs DIM `00009e99` on Arrow_1; selected index equal
to count runs DIM on Arrow_2 (`80177570..80177598`). Thus middle selections
restore both arrows automatically; this is not a permanent dim latch.
The original DIM track gives alpha 100. NORMAL `6ebbfb68` exists but this
Update path does not call it. If selected is -1, Update substitutes the
view head. Existing mouse-click arrow message responses remain authored;
this research does not port PC pointer/grab behavior.
