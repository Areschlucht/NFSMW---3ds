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
