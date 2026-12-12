# Runtime inputs for the original two-channel car material

`mw_harmonic_raw` and `mw_harmonic_mesh` connect the recovered packed geometry,
material bank, model-local context and harmonic vertex functions. They do not
replace the current renderer or assert completed visible material fidelity.

## Loading and exact mesh binding

`mw_harmonic_raw_open` accepts an NHR1 or NHR2 packet plus the actual current NFM body
and NWA wheel-rig byte buffers. It allocates nothing and reads no files. The
body and rig buffers may be released after admission; NHR backing bytes remain
borrowed and immutable. Admission validates packet sizes, strides, reserved
fields, CRCs, finite transforms, the explicit current attachment forms and all
corner/part indices. It compares SHA256 of the actual body and rig bytes with
their packet bindings. The original geometry SHA remains provenance: runtime
does not require or pretend to validate the original archive itself.

Admission also reconstructs every current expanded position and normal from
the *retained original integers* and the F64 attachment matrix. It derives the
normalization center/extent from those original positions and requires every
position/normal float word to match the bound NFM. This avoids relying on the
lossy float32 center from an external origin sidecar. Original ints are never
inferred from normalized or fitted NFM vertices. The exact derived double
normalization is exposed in the admitted view. NWA/body CRC binding, contiguous
NFM batches and every part's wheel-group agreement are checked too.

Current packet attachment forms are static identity, original TireOffsets
attachments and the documented provisional BMW arch attachments. Unsupported
future matrix forms fail admission. The retained original source-header matrix
is audited/exposed, not automatically applied a second time to existing art.
The private exporter and staging provenance remain responsible for the original
source extraction; CRC and matching the current body are not a claim that an
arbitrarily rewritten source packet is authentic original game data.

## Loading plan and alias ownership

Use `mw_harmonic_mesh_work_words` to allocate a loading-only hash workspace,
then `mw_harmonic_mesh_requirements` to obtain exact binding/sample/corner
capacities. Allocate caller-owned arrays and admit with
`mw_harmonic_mesh_build`. The loading hash workspace can then be released.
The plan borrows the NHR packet and the supplied storage. Material coefficient
and state words are copied; names remain borrowed from the material bank.

A binding is a distinct `(part,selected material key)` pair. A lighting sample
is a distinct original `(part,original material key,COLOR0 index)` cache alias.
Current source packets have equal COLOR0/COLOR1 indices. Each shared alias must
retain the same original position/normal indices, packed values, selected
material and COLOR1 index. Conflicting aliases fail instead of allowing an
unrelated globally deduplicated GPU vertex to receive another material's colors.
`corner_to_sample` retains the full expanded corner mapping.

The current BMW has52 bindings and7835 unique lighting samples for23112 expanded
corners. Material keys resolve through the actual156-record NHM bank. The
source-proven BMW CARSKIN-to-METPAINTSILVER selection is already in its NHR.
The other four starters retain unresolved selected key0 for CARSKIN. Their
geometry packets admit, but the lighting plan returns
`MW_HARMONIC_MESH_UNRESOLVED_MATERIAL`; it never substitutes the preview's white
paint or silently copies BMW silver. A nonzero absent material returns a
distinct missing-material result.

## Frame preparation

`mw_harmonic_mesh_shade` takes the actual world light context, actual original-
layout model matrix for **each raw part**, actual world camera, frontend/game
state and explicit source harmonic parameters. It clones the verified source
local context and prepares each binding once, then shades each original cache
alias once into both four-byte raster colors. The caller supplies prepared
storage and output sample-color storage; the frame function allocates and reads
no files. The GPU adapter expands colors using `corner_to_sample` and converts
bytes to normalized color by255. It must not use the old global NFM dedup map.

The caller composes the current animated raw-part transform. Passing the same
whole-car normalized NFM matrix for every part would be incorrect for fitted
wheels and moving attachments. This API deliberately does not choose a generic
inverse, silently apply source header transforms, invent world-light selection,
select the material-enabled branch, or provide substitute reflection pixels.
Both output arrays are frame candidates and must be discarded on failure;
existing submitted GPU data should remain owned by the renderer until fenced.

## Verification

```
python tests/test_harmonic_mesh.py PRIVATE_NHR_DIRECTORY STAGED_RUNTIME PRIVATE_NHM
```

ASan/UBSan admission covers all108423 current expanded corners across the BMW,
Cobalt, GTI, IS300 and Punto, both NFM versions currently used, actual file hashes,
position/normal reconstruction and wheel groups. Corrupted body/rig bytes,
rewritten fingerprint, changed raw position and inconsistent wheel mapping fail.
BMW frame preparation compares46224 expanded corner/channel results across a
frontend and an ingame case with independently composed calls to the existing
verified context/prepare/vertex functions. Every sample result matches. The
test then releases loading scratch, checks missing material/capacity/type
boundaries and rejects a conflicting original color-cache alias. The four
unresolved starter paint paths reject explicitly.

This verifies native component integration and topology, not a new whole-original
execution or GPU pixel comparison. Existing harmonic/context numeric modules
retain their separate original-instruction proofs. The test contexts and part
transforms are controlled integration inputs; the real renderer still supplies
actual scene owners, lights, animation and material-enable state.

The two new implementation files pass pinned ARMv6k compilation with strict
warnings and contraction disabled. Reported individual stack frames are504bytes
for raw admission,336 for the SHA block,240 for plan build and208 for frame
shading. Prepared binding caches and vertex/color arrays remain caller-owned;
no large per-frame array is placed on the ARM stack. No physical-console cost
or whole-game fidelity claim follows from these compile/host checks.

## Original strip flags: NHR2

The optional builder argument `--format-version 2` exports NHR2 without changing
the default NHR1 output. Its header magic/version are `NHR2`/2; counts, strides,
offsets, hashes and CRC policy remain the same. In each32-byte corner record,
byte9 holds the low byte of original `eStripEntry.Flags`, byte10 holds the part
index0..127, and byte11 holds the high flag byte. All other fields retain their
NHR1 offsets and values. The native reader exposes the format as `raw.version`
and the full word as `corner.source_strip_flags`, with `flags_known=true` only
for NHR2. NHR1 retains its zero byte9 and uint16 part at10, and explicitly reports
unknown strip flags. Magic/version mismatches fail admission.

These flags come directly from original descriptor bytes6..7, big endian. They
are distinct from `VertexDescription` at12 and `VertexFormat` at13. The original
`eDataRender.Render` consumer uses flag0x100 when determining the material-enabled
argument for the harmonic GPU graph, after its separate object/global/texture
masks. The input module retains the compiled word; it does not invent those
later masks or equate every compiled flag with final enabled reflection.
CPU lighting aliases remain independent of that draw-state flag. The GPU range
builder must preserve the individual corner flags when forming draw ranges.

Private NHR2 outputs are under `car-lighting-source/raw-vertices-v3/`. All108423
corner flag words match the corresponding original source `eStripEntry` bytes;
the private manifest retains each corner's original descriptor index for this
audit. BMW has20190corners with0x4180 and2922 with0x4080. Geometry/material fields,
part transforms and full body/rig SHA bindings are unchanged. Re-exporting the
default NHR1 path separately produced byte-identical packets for all five cars;
the old private v2 files were not overwritten.

Both NHR versions pass the complete native sanitizer admission/frame tests.
The standalone flag provenance check is:

```
python tests/test_harmonic_raw_flags.py PRIVATE_NHR2 CANDIDATES BMW_GEOMETRY PRIVATE_NHR1
```

Its private report is `raw-vertices-v3/strip-flags-verification.json`. Strict
ARMv6k compilation remains clean after the dual-version extension; the raw
admission frame is now504bytes and the frame shader remains208bytes.
