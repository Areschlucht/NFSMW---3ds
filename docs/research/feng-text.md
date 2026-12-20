# Original FEng plain-text layout

`mw_feng_text_layout` converts bounded UTF-16 and the original FEString
formatting fields into local glyph quads using the complete converted original
font metrics. It creates no font, fallback artwork or new texture. The renderer
supplies the object's original transform, parent hierarchy and color; this
module supplies original glyph positions and normalized atlas UVs.

The original USA GameCube functions are `FEngFont::RenderString` at `8016e460`,
`GetNextWordWidth` at `8016ea84`, `GetCharacterWidth` at `8016eb24`,
`GetLineWidth` at `8016ec98`, `GetTextHeight` at `8016eec0`,
`ConvertCharacter` at `8016f0d0`, and the two justification helpers at
`8016f118`/`8016f150`. Several upstream reconstructions are marked `UNSOLVED`;
the native implementation follows the actual executable branches and was
compared with their unpatched numerical producer, rather than assuming that
the reconstructed C++ is already correct.

## Interface and supported behavior

`MwFengTextRequest` contains UTF-16 code units with an explicit length excluding
NUL, the original object flags, original Format, Leading and MaxWidth, and an
explicit string-address input described below. An embedded NUL, unsupported
control character, unknown Format bit, excessive length or invalid leading
conversion is rejected before emitting any quads. Strings are bounded to 4096
code units; the renderer never needs a host or operating-system font.

The original Format bits are horizontal center `1`, horizontal right `2`,
vertical center `4`, vertical bottom `8` and word-wrap `16`. Center takes
priority when both center and right/bottom are present. The module preserves
original LF/caret line breaks, carriage-return skip behavior, word wrapping,
leading-scale/truncation, line-start space handling and original Unicode
conversion. Character conversions include `0099` to trademark `2122`, `009c`
to `0153`, `00a0` to space, and the original `ff80..ffff` low-byte conversion.
Missing glyphs are skipped as in the original and counted explicitly; no
replacement glyph is synthesized.

The callback receives one original local quad, its converted Unicode and source
code-unit index. Original geometry clamps the quad's width to at least four
units while retaining the actual glyph height. Its right UV is
`(glyph.u + glyph.width + 1) / atlas.width`, which differs deliberately from
using the clamped quad width as the UV extent. Kerning uses the previous raw
UTF-16 code unit. The original rendering advance calls GetCharacterWidth with
**Format**, while the measurement helpers use **object Flags**; that distinction
is retained, including the original unusual behavior when literal-newline
flags are combined with formatting.

Enabled `$icon$` markup is explicitly rejected before emission. This also
defers the original `$$` escape behavior; the module does not silently treat
an enabled icon request as a text glyph. Dollar signs may be rendered literally
when the original object flags disable that markup via `0x820`. Button texture
requests, localized label resolution, bidi/complex shaping and renderer color
packing are outside this module.

The callback may be omitted for measurement. The result contains original
first-line width, text height, final pen position, emitted-quad count, missing
glyph count and rendered line count. Unsupported input leaves result metrics
unchanged and emits nothing. A callback may explicitly stop a valid traversal;
earlier callback side effects are then retained, and result metrics are not
published.

## Outer MaxWidth shrink and dynamic text

The glyph producer is only part of `cFEngRender::RenderString`. The outer
renderer at `8016b748` measures the first line with flags zero, MaxWidth zero
and wrapping disabled. At `8016b8e0..8016b920`, if the authored MaxWidth is
nonzero, that first-line width exceeds it, and Format does not request wrapping,
it computes `MaxWidth / width` and postmultiplies the text render transform by
`diag(scale,1,1,1)`. It shrinks X only. This is separate from changing the
glyph's atlas rectangle, font size, Y scale or line leading. The original uses
the first measured line, rather than automatically taking the widest of all
lines.

`mw_feng_text_scale_x` exposes that exact decision and factor.
`mw_feng_text_scale_transform` applies the original bMulMatrix arithmetic order
to a caller-owned render matrix, supporting in-place output. Call the latter
only when the factor is less than one, preserving the original bypass when no
shrink is needed. Apply the result as the text transform; multiplying individual
local X positions instead changes the order of floating-point rounding.
Many original main/alias strings have explicit MaxWidth fields, so leaving this
outer pass out can make an otherwise correct original font appear too large.

`mw_feng_text_literal_flags` reproduces the valid FESetString/FEPrintf update:
`flags | 0x00400002`. Flag value `2` selects the dynamic literal instead of consulting
the object's localization hash; `0x00400000` marks code dirty. FESetString
retains the existing localization hash. Conversely,
`mw_feng_text_localized_flags` reproduces FEngSetLanguageHash's
`(flags & ~2) | 0x00400000`; its caller also sets the new label hash. The helpers
do not own string memory, send label callbacks or invalidate a GPU cache.

The original main-menu controller prints the profile name into
PLAYERNAMEGROUP (`b514e2d8`). Its text child is object hash `eb406fec`, with
authored buffer length 21 in MainMenu, MC_ProfileManager and MC_DeleteProfile.
The original DoFEngPrintf at `80132528` terminates the formatted byte buffer at
the existing `mulBufferLength - 1` when that capacity is below 1024, before
assigning the string. Thus this authored profile-name presentation permits 20
formatted bytes. That is a display limit, not permission to truncate the saved
profile or alias. A native setter must preserve the separate label and literal
state and the original controller's visibility rules.

No enabled `$icon$` request was found among the authored literal strings or
their resolved original English labels in MainMenu, MainMenu_Sub, PressStart,
MC_ProfileManager or MC_DeleteProfile. Markup remains explicitly deferred for
this milestone, rather than adding unnecessary substitute controller icons.

## Confirmed address-dependent original width quirk

The shipped GetLineWidth passes a pointer's truncated low bits as the kerning
previous character. At `8016ed58` it executes `addi r5,r31,-2`; at `8016ed60`
it executes `extsh r5,r5`, **without loading the UTF-16 character at that
address**. This is separate from the proper character loads used by the glyph
rendering and advancement paths.

The bounded reference confirms that identical body-font text `Ta` has measured
first-line width **21** when its original string-address low 16 bits are `82`,
and width **22** when they are `4096`. The second character's address becomes
`84` in the first case, accidentally selecting the `T` kerning pair. Centered
rendering therefore shifts by half a source unit between those allocations,
even though glyph placement/advance uses proper previous-character kerning.

The request exposes this as `source_string_address_low16` rather than silently
repairing the original bug or claiming an unknown address is zero. Original
FNG layout data does not supply the later heap allocation address. A native
port can explicitly pass its actual string pointer's low 16 bits to preserve
the original algorithm on its own allocations; that cannot establish identical
GameCube heap-dependent centering or wrap boundaries. An original measured
address can be supplied for an exact comparison. Glyph geometry and advancement
remain independently verified against the original producer.

## Verification

`tools/verify_feng_text.py` executes the SHA-pinned unpatched original layout,
conversion, glyph and kerning functions. Explicit hooks replace only color
conversion and renderer transform/submission side effects. AddPoly's original
nine floating-point arguments are captured before renderer submission; no
width, glyph, position, wrap decision or font metric is supplied by a hook.
The boundary is the producer's submitted quads, not the final GPU pixels.

On 12 December 2026, **1212 layout cases and 10106 quads** matched bit for bit
across all three original fonts. Cases include left/center/right and
top/center/bottom combinations, multiline strings, leading, wrapping, missing
glyphs, original special-character conversion, object-flag combinations and
multiple pointer-low-bit values. Original line-width and text-height results
also matched. Twelve unsupported-input tests confirmed preflight rejection
without emitted quads or result mutation. The private report is
`/workspace/port-research/feng-fonts-20261212/text-verification.json`.

This verifies the supported numeric text producer. It does not establish a
complete original menu, localization coverage, icon markup, exact original
allocation addresses, parent transform composition, clipping, color packing,
blending, GPU output or physical-hardware performance.

Additional `--outer-only` verification executes the unpatched outer-renderer
fragment `8016b894..8016b924`, including the original identity/matrix
concatenation callees, and the original setter flag-update tails. It passed
360 shrink/no-shrink decisions, 54 actual scale-matrix concatenations with
nontrivial finite input matrices, and 1032 literal/localized flag updates.
Sixteen rejection checks preserve outputs. This bounded fragment evidence
does not exercise localization lookup, string allocation, special-sequence
conversion, label callbacks or a complete outer render lifecycle. Private
result: `/workspace/port-research/feng-fonts-20261212/text-outer-verification.json`.
