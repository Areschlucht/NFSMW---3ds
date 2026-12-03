# Original ambient-shadow strip GPU state

The numeric shadow producer's packed colour and admitted strips are not the
final raster colour or a proof that any pixel passed the depth test. Two
missing consumers materially weakened the initial native integration.

## Depth comparison

`DrawAmbientShadow`802D06D4/073C calls `exBeginStrip`/`exEndStrip`.
`exEndStrip`8010E948 forwards to `eEndStrip`8010E698. The latter binds the
actual texture at8010E6FC and calls `eSetBlendMode(texture,0)` at8010E708.
CARSHADOW's original texture metadata is blend_mode1, alpha_test_mode2.

The real `eSetZBuffering`801064FC helper is executed, not replaced with a
mocked compare choice: its GX call at80106540 supplies
`GXSetZMode(1,3,0)`. GX compare3 is **LEQUAL**, with depth writes disabled.
The native reversed-depth equivalent is **GEQUAL**, with colour writes only.
The initial strict GREATER comparison rejected coplanar shadow geometry.
This evidence does not require inventing a world-space ground offset.
The original blend selector supplies SRCALPHA/INVSRCALPHA and disables alpha
comparison for this texture's alpha_test_mode2.

## Colour conversion and shader scale

The shadow producer passes `(alpha<<24)|0x808080` to `exAddColour`8010E8C8.
That wrapper forwards to `eAddColour`8010E808, which stores the word big-endian
and calls `rgbatoargb`8010E7D8. The helper maps the input bytes A,R,G,B to
FIFO bytes `B>>1, G>>1, R>>1, (A<<1)&254`.

`eEndStrip` then selects `psModulate`8010BB00. The original two TEV stages are:

1. Copy raster colour/alpha into REG0, scale TWO, clamp enabled.
2. Multiply REG0 colour/alpha by texture colour/alpha, scale ONE, clamp enabled.

For source packed word18808080, the whole original colour helper returns
FIFO40404030: RGBA64,64,64,48. The first TEV stage produces RGBA128,128,128,96.
Thus a native single-stage texture*primary specialization needs alpha96,
not the producer's alpha24. The source RGB halving and shader doubling cancel
for this even128 grey. Frontend source alpha110 becomes FIFOalpha220 and
clamps to255 in the first TEV stage. Alpha conversion wraps at128 before that
clamp; it must not be simplified universally to min(4*A,255).

`mw_original_strip_fifo_rgba` and `mw_original_strip_modulate_rgba` return
explicit RRGGBBAA words. They contain no GPU state or assets. The latter is
the primary value immediately before the original texture multiplication;
the native texture multiply and blend retain their own precision constraints.

## Reproducible checks and scope

`tools/capture_ambient_shadow_gpu_state.py` pins the supplied executable SHA,
executes1280 complete `rgbatoargb` calls (all256 shadow alphas plus1024 seeded
general words), and compares all results with the native helper. It separately
executes the original psModulate setup and asserts both exact TEV input/op
graphs, including SCALE_2/CLAMP/REG0. The shadow's actual blend selector runs
through the original depth helper and observes GXSetZMode at its API boundary.
No original code/data is committed.

Private report:
`/workspace/port-research/shadow-bounds/native-v1/gpu-state-verification.json`.
The C regression cases also pass ASan/UBSan. These checks do not prove final
PICA visibility, full original sampler state, view projection/depth precision,
all outer car-render admission gates or frontend scene selection. Runtime
pixel comparison remains a separate required check.

## Source camera-centred Z-sort bias

The compare correction alone does not reproduce the original matrix path.
CarRenderInfo.Render802CC9A4..CA30 fills the strip matrix r31 from the original
`eMathIdentityMatrix`80468190 and actual car translation. At802CC8D0 it obtains
the actual distance from camera eye to the CarScaleMatrix translation using
`bDistBetween`8006098C. At802CCA84..CA90 it computes, in source float order,
`scale=(distance-.25)/distance`; .25 is the actual constant at8040AD54.

With the same normal draw-argument0 gate used by the ambient call,802CCAB4
invokes `eView::BiasMatrixForZSorting`800FB9A0 for r31. This helper scales the
linear part and replaces the translation by `eye+scale*(position-eye)`.
802CCABC..CAF0 then multiplies by translation(-carPosition). Thus the matrix
sent to the ambient strips maps a source world point to
`eye+scale*(point-eye)`. `eEndStrip` multiplies this matrix by the actual view
matrix. Mathematically the result scales camera-space XYZ while leaving the
homogeneous coordinate alone: screen X/Y remain unchanged and depth moves
toward the eye. This is the original camera-centred sorting bias, **not an
invented vertical lift or ground-height change**. The transform is still
needed even when LEQUAL admits exact ties, because separately transformed
visual and collision meshes can differ in floating-point depth.

`mw_original_shadow_view_bias` evaluates the actual source distance arithmetic
(Y square, fused X square/add, fused Z square/add, source Gekko reciprocal-square-
root estimate and two Newton steps), then the original subtract/divide order.
It rejects nonfinite inputs and zero distance without changing output; it
preserves finite negative source scales for the close-camera case.
`tools/shadow_view_bias_reference.py` compares519 cases against complete
original bDistBetween calls and the actual caller's scale instructions,
bit-for-bit, including close camera positions. The sanitizer regression checks
native guards and scale boundaries. Private report:
`shadow-bounds/native-v1/view-bias-verification.json`.

Multiplying the native shadow-only view matrix's top three rows by the verified
scale expresses the same homothety in exact mathematics. Native matrix/product
rounding and GPU depth precision remain transport limitations and must be
checked in actual rendered frames. The unmodified view must remain available
for the car and subsequent scene draws. Neither normalized NFM bounds/center
nor the car preview extent belongs in the source distance input.

Frontend flow3 uses the same ambient path and sorting bias. The caller's
802CCB88..94 branch explicitly skips the later separate projected/Keith shadow
when gameflow3. SetCurrentSunInfo800FDA3C chooses the global MIDDAY profile, or
SUNSET only when GetCurrentTimeOfDay returns1; this selector has no garage-
specific sun branch. Current MIDDAY admission therefore covers source TOD0,
not an automatic day/night system.
