# Original icon-scroller geometry and selection

`mw_feng_scroller` supplies the original numeric layout/update behavior used by
`IconScrollerMenu` for MainMenu and Profile Manager. It does not create assets,
replace the original FNG object tree or invent icon positions. The caller binds
the supplied `option_N` image objects and their original textures, reads the
live initialized `OPTION_MASTER` center, and supplies each slot's original
width/height in source option order.

The center provider is an important recovered-source correction. The shipped
constructor at `80172510` saves argument r5 (the `master` string) into r29,
then hashes/finds/reads/hides that object at `80172628..80172658`. The caller
passes `OPTION_MASTER`. The recovered C++ instead names `ICON_SCROLL_REGION`
in that block; using that source expression shifts the layout and leaves the
master template visible. The numeric helper takes explicit center coordinates
so that source-provider correction requires no invented geometry change.

The original constructor uses a 350-unit viewport, spacing -5, four bookends,
a 0.2-second cubic channel in mode zero, white idle color, transparent-white
fade color and nine screen-tick fade steps. These constants come from original
`IconScroller`/`IconScrollerMenu`, not new authored content. The existing
44-byte native cubic module is the same original `tCubic1D` used here.

Two bookends precede and two follow real choices. A six-choice main menu binds
`option_1..option_10`; logical choice zero is `option_3`. With the original
64-pixel slots, source X positions are 0,59,118,... and the initial selected
choice's cubic offset is -118. Other source slot widths accumulate in their
original order. Bind slots by their original name hash, not the FNG file's
object order, which is not option order.

`mw_feng_scroller_pose` reproduces `PositionOption` (`801730bc..801732c8`),
`Scale` (`8017301c..801730bc`) and `UpdateFade` (`801732c8..8017354c`). This
includes the 1.5-unit center plateau, cubic inward edge displacement, clipping
after displacement, fade multiplication, center alignment, channel interpolation
and grey alpha150. Output is final source image center, size, ARGB color and
visibility. The final get-top-left/set-top-left round trip is retained, with
separate getter multiplication/subtraction and fused setter addition.

`mw_feng_scroller_frame` returns every current slot pose **before** advancing
the fade and cubic, matching original `IconScroller::Update` order. Fades move
one step per controller screen tick, independent of the seconds used by the
cubic. Fade-out stays active at zero; fade-in ends at its maximum. Delayed
updates preserve both state and caller pose outputs. Original controller
callbacks can start fade-in/out and gate input independently of this geometry.

Movement follows original nonwrapping `Scroll` (`80172df4..80172ed4`): skip grey
entries in the requested direction, stop at real list boundaries, and select
only a different, non-grey candidate. The helper uses logical choice indices
0..N-1; the corresponding source image slot is choice+2.

## Focus and original scripted behavior

Changing selection is more than moving a rectangle. The original binary
`IconScroller::SetSelection` (`80172c04..80172ce8`) disables every option's own
button name hash, enables the selected option and calls `FEngSetCurrentButton`.
The recovered source's loop using the master name is inaccurate. Button enable
clears `FF_IgnoreButton=0x04000000`; disable sets it. It does not clear
`FF_IsButton=0x10000000` or set additional dirty flags.

`FEPackage::SetCurrentButton` (`8018acf4..8018adbc`) queues, in order:

1. `0x55d1e635` unhighlight to the previous object, source null.
2. The same unhighlight to sound destination `0xfffffffb`, source previous.
3. `0xabc08912` highlight to the new object, source null.
4. The same highlight to sound destination `0xfffffffb`, source new.

Null old/new pointers omit their corresponding pair. The function itself has
no equality guard: selecting the same object can still send both pairs. The
scroller's ordinary movement avoids that call when selection has not changed.
The caller must dispatch authored MsgR responses; it must not invent default
HIGHLIGHT/UNHIGHLIGHT script selection if a response is absent. Icon size/color
emphasis is primarily the scroller's position/fade behavior.

The native helper deliberately returns geometry/selection rather than invoking
messages or modifying all scripts. Original `FEngSetPosition`/`FEngSetColor`
also modify matching base keys and invalidate track caches, while `SetSize`
writes image size directly. A renderer applying the poses after player updates
gets the controller's final image fields, but that alone does not establish
all-script mutable base-key parity. That engine integration remains explicit.

## Verification

`tools/verify_feng_scroller.py` executes the unmodified original
PositionOption/Scale/UpdateFade and original image center, size, top-left,
visibility and color setters on a scriptless FEImage fixture. It compares all
final center/size float bits, color bytes and clipping decisions. The recorded
run checks 2,048 varied configurations and 2,000 slot poses through 200 animated
frames with zero mismatches. The 200 resulting cubic channel states also match
the original cubic executable, not an independently chosen easing curve.

An additional 512 original nonwrapping Scroll decisions cover boundaries and
grey patterns. The reference captures the selection request at the original
SetSelection call boundary; focus effects are separate. Rejected invalid frame
times/capacities preserve state and all caller outputs, as does delayed update.

```sh
PYTHONPATH=/path/to/python-deps python tools/verify_feng_scroller.py \
  --dol /private/Speed.dol --output /private/scroller-verification.json
```

No original assets or executable bytes are committed. This verifies scroller
numerics and navigation decisions, not the complete menu controller, save/load,
audio reactions or original-game equivalence of the entire frontend.
