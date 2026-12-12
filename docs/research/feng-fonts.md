# Complete original frontend font metrics

`tools/build_feng_fonts.py` converts every glyph and indexed kerning record in
the three supplied font chunks. It does not subset, rasterize or generate
artwork. The corresponding NFR1 atlases retain their original resolution,
pixels and texture key, using the separate original-resource converter.

| Original font | Texture/font key | Atlas | Glyphs | Kerning records | Height state |
| --- | --- | --- | --- | --- | --- |
| FONT_MW_BODY | `545570c6` | 256×256 | 237 | 62 | 23 |
| FONT_MW_TITLE | `e0463afa` | 512×512 | 231 | 88 | 44 |
| FONT_MW_CUSTOM_NUMBERS | `c7bd87ce` | 128×64 | 11 | 3 | 45 |

Body metrics come from supplied GLOBALA, SHA-256
`980351c79b54ea5f4f4d368a0a4e542b44a74f30c48386c1b60858a4fe5e50e2`.
Title/custom metrics come from supplied decoded FRONTB_VM_NGC, SHA-256
`6a815221485bca9ea44c16ab9729255f816167606ba4fdd0873e583ecbbdc1c8`.
Their atlases come from supplied FRONTB, SHA-256
`bc3c7c33d8b2620deaa5506da8c43c7cecd6fa5ea3d3f369d8baf4bbee753920`.
The converter verifies the associated NFR1 key, archive hash, dimensions,
length and checksum. Font metadata is not used to invent a replacement atlas.

## Original schema and lookup

The matching GameCube debug ELF describes `RealFontOld::Font` as 128 bytes and
`Glyph` as 16 bytes, agreeing with the actual FNTG data. A font chunk has two
256-byte bounded names followed by FNTG. Bytes after the terminator in the
original name buffers are not assumed to be zero.

A glyph preserves Unicode u16, width/height u8, atlas U/V u16, **signed**
advance-Y/offset-X/offset-Y i8, kerning count u8, kerning index u16 and
**signed** advance-X i16. Original numeric glyph fields are big endian.
Glyph records are strictly ordered by Unicode. Native lookup is exact; a
missing Unicode does not become a guessed character.

All three fonts have the original indexed-kerning flag `0x40000`. Original
`GetKern` at `80386c20` selects the glyph's segment from the font table and
linearly searches its records. Each four-byte record contains previous Unicode
u16, signed adjustment i8 and a current-character low byte. **The segment is
not sorted by previous Unicode**, so binary searching it would be incorrect.
The segment ordering and every adjustment are preserved. Missing pairs return
zero. The table's leading count word is stored little endian in these supplied
files; the original indexed path does not read it. The converter checks that
this observed count equals the complete extent of the glyph segments.

The 24 original state words are preserved verbatim as numeric 32-bit words.
The original height state is exposed as an integer. The separate source
`mSize` word is preserved without guessing the meaning of its packed/high bits;
it is not trusted as the supplied chunk extent. Source version, flags, center,
ascent and descent are also retained. These font keys do not appear in the
original `ExtraFontDataTable`; their original constructor defaults are baseline
offset zero and leading scale one. No locale suffix is stripped or synthesized
for these three supplied names.

## Native NFF1 view

The runtime API is in `mw_feng_font.h`: allocation-free open, metadata view,
glyph lookup, indexed kerning and raw-state lookup. Data remains caller-owned
and immutable. Failed calls preserve outputs. Open rejects invalid lengths,
checksums, names/key bindings, unsupported indexing, duplicate glyphs or
kerning pairs, out-of-atlas rectangles, invalid numeric metadata and invalid
segment extents before publishing the borrowed view.

NFF1 uses little-endian numeric fields and a 416-byte header:

| Offset | Meaning |
| --- | --- |
| 0..15 | Magic, version 1, total bytes, CRC32 of bytes 16 onward |
| 16..47 | Metrics source archive SHA-256 |
| 48..79 | Original complete font-chunk payload SHA-256 |
| 80..111 | Font key, texture key, glyph count/offset, kerning count/offset, atlas width/height |
| 112..119 | Baseline offset and leading-scale floats |
| 120..151 | Source version/flags/size word, integer height, signed center X/Y, ascent/descent |
| 152..159 | Header size 416, reserved zero |
| 160..223 | Zero-padded original font name |
| 224..287 | Zero-padded original atlas texture name |
| 288..383 | All 24 original state words |
| 384..415 | Atlas source archive SHA-256 |
| 416 onward | Complete 16-byte glyph table, then complete four-byte kerning records |

The consumer should bind the atlas by `texture_key` and verify its original
archive hash against `atlas_archive_sha256`, rather than treating the metrics
source archive as the atlas source. The title metrics and atlas deliberately
come from different original archives.

Private converted files and full provenance are under
`/workspace/port-research/feng-fonts-20261212/fonts/`. Their filenames are
`545570c6.nff`, `e0463afa.nff`, `c7bd87ce.nff`, plus `manifest.json`.
Only source, tooling and this report belong in source Git.

## Verification and limits

`tools/verify_feng_fonts.py` checks all 479 converted glyph records and all
153 kerning records. Against the SHA-pinned unpatched original executable,
2015 original `RealFontOld::BSearch` calls at `80386cb4` and 2548 original
`GetKern` calls at `80386c20` matched the native view, including every positive
pair and sampled misses. All 72 original state words matched.

The ASan/UBSan harness scans all 65536 Unicode values for each font, rejects
every possible byte truncation using exact-size allocations, and rejects a
bit change at every byte. Additional tests reject 54 CRC-valid malformed packs
and 18 malformed original-font payloads, including duplicate glyphs/kerning,
out-of-bounds offsets, non-finite fields, invalid bindings and unterminated
names. Failed opens preserve the existing valid view. Private verification:
`/workspace/port-research/feng-fonts-20261212/verification.json`.

This establishes the supplied three-font metrics, lookup and indexed kerning.
It does not establish FEng markup, joystick-button icons, localization,
character conversion, wrapping, leading application, justification, original
font-alias replacement policy or final UI rendering. Requests for other fonts
remain explicitly unresolved; these three fonts are not silently substituted.
