# Original FEng image geometry and render traversal

`mw_feng_quad` converts decoded original image state into the original four
source-space vertices. It adds no artwork and has no GPU/SDK dependency. Input
images use the actual 84-byte `FEImageData` layout; colored images supply their
four additional signed BGRA colors separately. The caller supplies the already
computed original render transform and effective object color. Generic glyph
rectangles can use `mw_feng_quad_rect` with converted UVs and packed colors.

## Geometry and UVs

Original `RenderImage` `8016b218..8016b470` and `RenderCBVImage`
`8016b470..8016b748` add a `(320,240,0)` screen translation, establishing the
original 640×480 coordinate system. `FERenderObject::AddPoly`
`80167f10..801680d0` transforms unit corners in top-left, top-right,
bottom-right, bottom-left order. Their local corners are `(-.5,-.5,1)`,
`(.5,-.5,1)`, `(.5,.5,1)`, `(-.5,.5,1)`. It then forcibly sets each output Z
back to the input Z (1 for images). Transformed Z is not the painter-order key.

The generic rectangle helper preserves the same rule for arbitrary `x0/y0`,
`x1/y1` and local Z, including reversed rectangles. Its transform excludes the
screen center; it adds that original offset itself. Do not add the center twice.

Image upper-left/lower-right UVs are multiplied by original texture dimensions
divided by their next power-of-two dimensions. The original helper at
`8016a878` returns **2 for dimension 1**, which differs from many common power
functions. Source texture dimensions are positive signed 16-bit values in the
original consumer; the native helper bounds them to `1..32767`. UVs may be
reversed or extend beyond `[0,1]`; sampler wrap policy belongs to texture state.

The returned ePoly flags are `EPOLY_APPLYASPECT=1`. This helper retains original
source coordinates and applies no invented aspect stretch. Mapping the original
viewport onto a 3DS render target remains an explicit platform step. Clipping
and multitexture masks return unsupported rather than being approximated.

## Colors and original GameCube stages

`FEngColorToEpolyColor` `8016a828..8016a878` divides each signed BGRA channel by
two with truncation toward zero, then packs numerical `0xRRGGBBAA`. It does not
clamp each source channel first. `mw_feng_quad_color` preserves that arithmetic,
including negative and large signed input behavior. The packed word is numerical
RGBA, not a byte-order promise: decode channels explicitly before writing a
little-endian GPU vertex format.

Plain images use the effective object/group-modulated color. Colored images use
their authored four vertex colors directly; the original method computes the
object transform/color but does not apply the resulting color to those vertex
colors. Source alpha-zero traversal still excludes the object.

The half-range ePoly color is **not** the final unscaled shader color. Executing
original `psModulate` `8010bb00..8010bcc0` and capturing its GX API arguments
establishes:

1. TEV stage 0 writes raster RGB and alpha into `GX_TEVREG0`, with both color
   and alpha operations using `GX_CS_SCALE_2` and clamping.
2. TEV stage 1 multiplies that register by texture RGB/alpha at scale 1.

The native quad therefore returns `raster_color_scale=2`. A caller that sends
raw half-range colors directly to a single ordinary texture modulation stage
will darken the UI and reduce alpha. For a source channel 255, the packed value
is 127; the original stage restores approximately 254, not an invented 255.
This verifies the original CPU stage configuration, not exact cross-GPU raster,
interpolation, texture-filtering or TEV/PICA rounding parity.

Original `eSetBlendMode` `801066d8..80106870` uses texture metadata rather than
forcing normal alpha blending on every image:

| AlphaBlendType | Original GX blend | Source factor | Destination factor |
| --- | --- | --- | --- |
| 0 | `GX_BM_NONE` (source copy) | Ignored | Ignored |
| 1 | `GX_BM_BLEND` | Source alpha | Inverse source alpha |
| 2 | `GX_BM_BLEND` | Source alpha | One (additive) |

Types 3–8 use the same normal alpha factors as 1. The function's `opt` argument
does not affect these choices. Original `AlphaUsageType==1` enables alpha test
`GX_GREATER` with reference **40 (`0x28`)**; other usage values disable the test
(`GX_ALWAYS`). Depth testing is enabled with `GX_LEQUAL`; opaque mode writes
depth and blended mode does not. The original default frontend render route
(`use_previous_data=0`) retains these metadata-driven blend/alpha settings:
its later default `psModulate` and unlit setup do not force a new blend mode.
Special `use_previous_data` shader routes are outside that default-mode result.

The targeted state check executes 90 combinations of original blend type,
alpha usage and `opt`, plus six complete default frontend CPU prefixes up to
primitive submission. GX API callback captures verify the resulting settings;
GPU texture binding, unlit channel setup and primitive submission are excluded
from that state check. Correct texture metadata is therefore necessary for
opaque title backdrops, alpha-blended logos/smoke/fonts, and additive glow art.

Group `GenerateRenderContext` clamps computed parent BGRA to `[0,255]` before
storing byte channels. Those bytes feed child `MakeRenderMatrix` modulation.
Casting out-of-range parent colors directly to unsigned bytes changes behavior.

## Traversal depth and visibility

Render matrices and sort traversal matrices are different original systems.
`mw_feng_quad_group_traversal` and `mw_feng_quad_sort_depth` preserve that
distinction; using `mw_feng_transform` with `Size=1` is not numerically identical.

Original `FEngine::RenderGroup` `801873d4..801875a0` constructs a traversal
rotation from `FEQuaternion::GetMatrix` `80184a10`, transforms the negative
pivot, adds pivot and position, and combines it with the traversal parent and
view matrices using `FEMultMatrix`. It **does not apply group Size**. The FEng
quaternion diagonal uses `1-(yy+zz)`, while the renderer's bQuaternion routine
subtracts squared terms sequentially. Traversal matrix/vector multiplication
also starts with the rounded Y product before fusing X; the renderer starts X
before Y. The native helpers preserve both separate operation orders.

`FEngine::RenderObject` `801875a0..80187698` transforms `Pivot+Pos` by that
traversal view/context matrix and queues only strictly positive resulting Z.
The original game interface view transform (`801334b4`) is identity. The
positive Z's float bits form a stable ascending radix-sort key in
`FEObjectSorter<1024>::SortObjects` `8019039c..801904d8`; ties retain depth-first
linked-object traversal order **in the sorted array**. The original
`FEGameInterface::RenderObjectList` `8013ee80..8013eee0` then predecrements its
count and consumes that array **in reverse**. Actual painter order is therefore
descending Z, and equal-depth ties draw in reverse traversal order. Sorting
ascending and drawing forwards puts high-Z background images over foreground
content. The bounded verifier captures the original virtual callback sequence
to verify this consumption step separately from the sort. The original per-package sorter capacity is
1,024; a bounded port should report overflow rather than corrupting memory or
silently dropping entries.

The original filters occur at separate layers:

- A group whose **source** `Col.a` is zero excludes its entire subtree.
- A leaf whose source `Col.a` is zero is not queued.
- `AddToRenderList` `8016bd2c` excludes leaf objects with flag bit 0 (invisible).
- `cFEngRender::RenderObject` `8016b968` additionally excludes flag bit 3.

`mw_feng_quad_make` combines these local leaf alpha/flag conditions. Group
traversal itself does not test invisible/bit-3 flags for descendants. Visibility
setters/message handlers may propagate flags separately; do not infer generic
parent-flag inheritance from the leaf filters. The original non-executing
editor predicate also differs from the recovered source: a group is excluded
when `!bExecuting && (int32_t)Flags<0`, not when its flags equal zero.

That editor condition does not hide PC-only title instructions in the retail
game. The original FEngine constructor stores execution true at `80185778`;
`cFEng` construction explicitly calls `SetExecution(true)` at `801338f4`.
The original constructor numeric store fragment and setter are checked by the
verifier. The executable's sole direct call to that setter is this true call.

The actual platform filtering happens at package load. Original
`cFEngGameInterface::PackageWasLoaded` `801335b0` runs
`FEngHidePCObjects::Callback` `80132e40` on package objects. If an object's flag
bit 3 is set, the callback invokes `FEngSetInvisible` `80130bb8`, which sets
`flags |= 0x02400001` (invisible and dirty bits) recursively on group descendants.
The callback also clears `FF_IsButton` on the specifically PC-marked object and
sets dirty-code. This is a generic authored flag policy, not an art-name rule.
It is safe to preserve `bExecuting=true` and apply the original load-time pass.

Four original callback-tree cases verify this distinction. For example, a PC
root with `0xc0000008` and descendants `0x50000000/0x40000000/0x40000000` becomes
`0xc2400009/0x52400001/0x42400001/0x42400001`. An otherwise similar retail root
with `0x40000040` leaves those flags unchanged. `PackageWasLoaded` subsequently
also runs `FEngTransferFlagsToChildren(4)`; that separate pass propagates bit 2
from flagged groups and is not the reason PC instructions disappear.

## Verification

`tools/verify_feng_quad.py` executes the complete original plain/colored image
methods and their numeric constructors. Texture lookup and allocation are
explicit caller-owned metadata/storage providers. Original `MakeRenderMatrix`,
screen composition, UV conversion, color packing, `AddPoly`, and vertex math
execute unchanged. Submission to GX is excluded. It additionally compares the
original group traversal numeric fragment, full FEngine leaf depth method,
general `AddPoly` rectangles, stable radix sorting, and original GX stage
configuration calls.

The recorded run uses 1,000 authored images and 256 synthetic images with/without
parents: 2,512 image quad outputs, 2,512 group/context matrix outputs and 2,512
sort-depth values match bit for bit. It also checks 512 general rectangles,
1,024 full-range signed color packing cases, 1,673 sorted objects and their
reverse-consumed virtual callback sequence (including equal-depth ties), and
16 original GX configuration calls. Invalid, unsupported,
hidden and alpha-zero calls preserve outputs. Reproduce with private inputs:

```sh
PYTHONPATH=/workspace/toolchains/python-deps python tools/verify_feng_quad.py \
  /path/to/Speed.dol --fng-directory /private/original-decoded-fng \
  --authored-limit 1000 --cases 256 --output /private/feng-quad-verification.json
```

These are bounded offline PPC/Gekko comparisons. They do not establish complete
FEng package/script/event playback, clipping, archive lookup, exact GPU pixels,
hardware performance or an original menu flow.
