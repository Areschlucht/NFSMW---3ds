# Original GC visual treatment: CPU state and five-stage compositor

The old `(246,255,201)/255` per-object multiplication is an artistic tint. It
is not the source GameCube visual treatment. Original source ColourBloomTint
values must not be substituted as per-object RGB gains either. The actual GC
effect consumes framebuffer copies through five TEV stages and two dependent
texture reads. This module recovers its data and numerical CPU stages, plus an
explicit post-sampling scalar compositor. Connected framebuffer rendering and
image comparison remain separate work.

## Authored look data and selection

`build_original_visual_look.py` checks the supplied USA ATTRIBUTES and DOL SHA,
then exports all five exact original visuallook rows: default, sunset, uves,
extreme_uves and copcam. NVL1 is1456bytes:96-byte header/provenance and five
272-byte records. The native reader validates extent, outer CRC, record/type,
unique keys/names, padding and finite bounded parameters. It borrows the packet;
profile names remain valid only while that packet remains alive.

Each record contains source collection key, name, all three original4x4 curve
matrices, ColourBloomTint and the four intensity/desaturation scalars. No source
parameter is inferred from a screenshot or from the old tint. The private
packet is `/workspace/port-research/visual-treatment/native-v1/visual-looks.nvl`.

`UpdateVisualLook802E70A8` directly selects copcam for state1 and, for state2,
default when `GetCurrentTimeOfDay` returns0 or sunset otherwise. The native
selection function implements only these direct selections. Pulse, UVES,
pursuit-breaker, weather and spatial look blends need their actual state inputs;
loading all five authored rows does not implement those transitions.

## Exact original CPU arithmetic

`mw_original_visual_curve` transcribes scalar leaf802E6548..65A4. It evaluates
the cubic Bernstein combination of the matrix Y components at byte4,20,36,52.
That original leaf ignores the authored X components. Float32 operations and
the original fused multiply/add ordering are preserved.

`UpdateVisualLook` puts BlackBloomCurve at instance+4, ColourBloomCurve at+44,
BlackBloomIntensity at+84, ColourBloomIntensity at+88, Desaturation at+8C and
ColourBloomTint at+94. `UpdateIndirectTexture8010F184..F2DC` evaluates both
curves on0..63 divided by64. Values greater than1 become the original .999f
constant; negative values are not silently clamped to0. For a table texel:

```
blackByte = low8(truncate((1-blackIntensity + blackCurve*blackIntensity)*255))
colourByte = low8(truncate((colourCurve*colourIntensity)*127))
```

The black expression uses the source fused operation. The native table returns
the original CPU big-endian word bytes `[0,black,colour,0]`. Index is
`(blackInput*64 + colourInput)*4`. This is a2D indirect texture, not an ordinary
RGB-to-RGB LUT. The following original copy loop8010F2E0..F398 swizzles it to
GX RGBA8 AR/GB planes: actual sampled RGBA is `[black,colour,0,0]`.

`RenderMWVisualLook8010F080..F140` converts Desaturation and each tint RGB by
multiplying255, truncating and taking the low byte. Desaturation fills K1 RGBA;
tint fills K3 RGB with alpha0. The source glow constant's first byte is50 and
is replicated into all K0 channels. Source values are not treated as a final
color-transform matrix.

## Captured original GX contract

`capture_visual_treatment_gx.py` executes the unchanged original
`psMWScreenContrast8010C804..CC58`, capturing47calls at explicit GX API
boundaries. It establishes five TEV stages, two texgens and two indirect stages.
Texture addressing/filtering, swap tables and EFB copies are separate source
consumers; capturing API arguments is not an original GPU pixel execution.

| Stage | Texcoord/map | RGB equation | Destination |
| --- | --- | --- | --- |
| 0 |1/2| texture2 RGB |REG0|
| 1 |1/0| mix(REG0, texture0, K1) |REG1|
| 2 |0/1| REG1 * texture1 black sample |PREV|
| 3 |0/1| PREV + mix(REG0 alpha, K3, texture1 colour sample) |REG2|
| 4 |1/0| mix(PREV, REG2, texture0) |PREV|

Every RGB stage uses ADD, zero bias, unit scale and clamped register output.
Stage0 alpha uses `2 * texture2.alpha * K0.alpha` with source regular TEV
rounding and clamp. Later alpha stages copy REG0 alpha. The native
`mw_original_visual_combine` implements this five-stage specialization using
the GX8-bit factor endpoint expansion and integer rounding. Its explicit input
is four already-sampled/swapped RGBA texels: original scene, intensity copy,
black lookup and colour lookup. It returns unblended RGBA. EFB conversion,
texture filtering/addressing/swaps and final blend state are not guessed by
that function.

Original stage2/3 indirect maps both read texture2/texcoord1,8-bit format, no
bias, no coordinate base/add-previous, unit coord scale. Stage2 uses matrix1,
stage3 matrix2, each source exponent1:

```
matrix1 = [[0,0,0],[0,.2f,0]]
matrix2 = [[0,.1f,0],[0,0,0]]
```

The source matrices' coefficients are quantized by GXSetIndTexMtx, not evaluated
as unlimited floating-point dependent coordinates. Original texture swap
consumers replicate lookupR for black and lookupG for colour. Their exact
sampler, dependent-coordinate and copy-filter rules must accompany any live
PICA implementation or reference image comparison.

## Verification and limits

`visual_look_reference.py` executes original CPU instructions for480cubic
calls, eight complete64x64tables including all four disable-flag combinations,
and five GX constant sets. It also executes all five complete original
RGBA8 swizzle loops and decodes their AR/GB planes. Expected values are compared
bitwise, not with a screenshot tolerance. Cache flush/invalidate calls are
explicit platform boundaries; original copy/arithmetic instructions remain
unchanged. Private numeric report lives beside the packet.

`visual_composite_reference.py` compares6400native scalar compositor cases with
a generic interpretation of the original47captured GX calls. Integer regular
TEV rules are cross-checked against the retained upstream Dolphin software
reference. This is a specialization/contract check, not original console GPU
pixel verification. ASan/UBSan tests cover every packet truncation, repaired-CRC
semantic corruption, duplicate records, invalid/alias outputs and source
profile selection.

No live-frame replacement, complete original bloom/reflections, dynamic look
transition or hardware performance guarantee follows merely from these CPU
comparisons. The exact visual treatment should be claimed only after its
framebuffer copy/filter/dependent-sampling/composite path is connected and
compared with the original game.

## Explicit framebuffer reference and PICA response inputs

`mw_original_visual_frame` adds a portable reference with explicit boundaries:

- AA-disabled RGB8 same-size framebuffer copy, source vertical filterID8
  `{6,6,8,10,8,6,6}` grouped as previous/current/next row weights12/26/12,
  divided by64 before intensity conversion. This preserves the source's50/64
  gain rather than normalizing it or inserting a guessed blur.
- Original GX intensity coefficients66/129/25 with offset16. The caller must
  choose final rounding explicitly: retained Dolphin GPU backend uses nearest
  (`+128` before `>>8`), while its legacy software encoder floors. These are
  emulator-reference choices requiring console image validation. Source AA,
  RGB6/565 conversions, EFB boundaries outside the supplied clamped image and
  differing capture/output grids are not silently inferred.
- Original matrix quantization0.2f*1024 truncated to204,0.1f*1024 to102,
  exponent1, producing GX S17.7 offsets `((204*I)>>3)<<1` for blackT and
  `((102*I)>>3)<<1` for colourS. Source texture init establishes clampS/T,
  linear min/mag and no mipmaps. The portable sampler follows retained
  Dolphin7-fraction-bit bilinear interpolation with the half-texel offset.
- The five-stage scalar compositor uses already sampled scene/intensity data,
  source constants and derived black/colour responses. No framebuffer alpha
  blend is applied. The original effect's blend-none state is separate from
  its still-meaningful intensity-dependent output alpha.

`build_visual_response.py` privately generates five512-byte response packets,
first256black and last256colour, plus source constant sets and hashes. The
input index is the actual sampled I8 value. They are derived from the genuine
curves, integer table and admitted clamp/linear lookup, not edited palette
values. Current private output is
`/workspace/port-research/visual-treatment/native-v1/responses`.

Frame/sampler APIs allocate no memory, perform no file I/O and reject unknown
AA paths, invalid extents or conflicting output ownership. Unit fixtures check
the vertical filter's gain/edges/padding, invalid inputs, response ownership
and identical in-place/out-of-place reference output. These do not replace
live PICA output comparison or source GameCube frame capture.
