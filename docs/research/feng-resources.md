# Original FEng texture conversion

`tools/build_feng_resources.py` converts the supplied original image and font
atlas pixels required by decoded FNG packages into native PICA texture bytes.
It uses the existing `nfs_tpk.parse` GameCube decoder and
`perf_tiling.tiled_rgba8(..., zero_transparent_rgb=False)`. It creates no art,
does not resize images, does not build a replacement background, and does not
apply a tint or opacity policy. Output is private original asset data.

The three input archives are pinned to the same SHA256 values used by
`tools/ui_build_assets.py`: supplied GLOBALA, GLOBALB and decoded FRONTB. The
decoded FNG files are checked against the existing frontend inventory when
`--inventory` is provided. Neither original files nor output pixels belong in
source Git.

## Binding resources without guessed assets

Each package retains its original request index, ID, filename, type, flags,
handle and user parameter in the manifest. Request IDs are **not texture keys**;
for example, requests for `MW_Logo.tga` have different IDs in different packages.
The texture key is the original multiply-by-33 hash (seed `0xffffffff`) of the
uppercase filename basename without its extension. Paths and case are normalized
for this lookup only. The complete name is hashed: TPK record names can be
truncated to 23 characters while the stored texture hash remains complete.

The builder checks the stored TPK key through the existing decoder. It rejects
arbitrary choice between same-key candidates whose decoded dimensions, RGBA or
original alpha/blend metadata differ. Equivalent candidates may share one file,
with all their source labels retained in package bindings.

Resources of type 1 (image) and 2 (font atlas) can resolve to converted textures.
Font bindings explicitly say that metrics are separate. Type 7
`(Multi-Textured Image)` remains a dynamic placeholder; it is not replaced with
invented pixels. Movies and other types remain explicit unresolved requests.
An absent texture means absent from **these three searched archives**, not
absent from all the files supplied by the user. Original PC-only widgets also
remain in the manifest and are not given replacement art.

`--extra-texture ORIGINAL_NAME` converts original textures that menu controller
code assigns at runtime. The initial three-menu conversion below includes six
requested original frontend textures. A later original Setup check found that
its CAR_SELECT request is OPTION_MASTER artwork, not the actual My Cars option:
that option uses **MAIN_ICON_CUSTOMIZE_CAR**, key `b0c46023`, which needs an
additional conversion. See `frontend-menu-controller.md` for the verified
controller bindings. The converter itself does not assign menu roles or claim
to implement a controller.

## NFR1 file contract

Each texture is `resources/xxxxxxxx.nfr`, where `xxxxxxxx` is its original
32-bit texture key. Integers are little endian. The header is 128 bytes.

| Offset | Type | Meaning |
| --- | --- | --- |
| 0 | 4 bytes | `NFR1` |
| 4 | u32 | Version 1 |
| 8 | u32 | Total file bytes |
| 12 | u32 | CRC32 of bytes 16 through end |
| 16 | u32 | Original texture hash |
| 20, 24 | 2 × u32 | Unchanged original width, height |
| 28 | u32 | Pixel layout 1: PICA RGBA8 described below |
| 32 | u32 | Payload offset, exactly 128 |
| 36 | u32 | Payload size, exactly width × height × 4 |
| 40, 44 | 2 × u32 | Original source alpha-test and blend byte codes |
| 48 | 32 bytes | SHA256 of the source archive |
| 80 | 32 bytes | SHA256 of original decoded row-major RGBA |
| 112 | 16 bytes | Reserved; all zero |

The payload is uncompressed GPU RGBA8 in **A, B, G, R byte order** with 8×8
Morton tiles, row-major tiles, and unchanged top-to-bottom source row order.
No vertical flip occurs. Dimensions must already be powers of two from 8 to
1024; the builder reports unsupported dimensions rather than padding/resizing.
RGB below zero alpha is preserved exactly, which matters when sampling around
transparent edges. There is no premultiplication or alpha threshold conversion.
GPU sampler state, original blend interpretation and UV conventions remain
renderer responsibilities.

`make_resource(texture, source_digest)` returns this file.
`inspect_resource(data)` validates bounds/version/layout/reserved bytes/CRC and
independently deinterleaves all GPU texels to verify the decoded RGBA digest.
Its `rgba` result is the complete original-size source image. `resolve_request`
retains request bindings and explicit unresolved reasons for conversion callers.

## Private conversion results

| Conversion | Original FNGs | NFR files | NFR bytes | Compared source texels |
| --- | ---: | ---: | ---: | ---: |
| All inventory packages | 99 | 121 | 4,530,304 | 1,128,704 |
| MainMenu, MainMenu_Sub, MW_LS_Splash plus six requested frontend textures | 3 | 29 | 2,948,224 | 736,128 |

All converted texels compare exactly, including all RGBA channels. There are
zero resized textures and zero generated replacement assets. The independent
inverse walks tile indices and deinterleaves Morton positions, separately from
the forward packer's coordinate/interleave loop.

The all-package manifest contains 1,678 original requests, of which 1,279 bind
to converted textures. The unresolved requests are 92 dynamic placeholders,
296 absent from the three-source lookup, and 11 non-image/font requests. These
are request counts across packages, not counts of unique missing textures.
The three-menu manifest has 54 original requests, 42 converted bindings, three
dynamic placeholders and nine unresolved requests; all six explicitly requested
extra original textures resolve. This does not establish that all dynamic
controller texture dependencies were requested or assigned their correct roles.

Private directories:

* `/workspace/port-research/feng-resources-20261212/all-original`
* `/workspace/port-research/feng-resources-20261212/menu-original`

Each directory contains `manifest.json` plus `resources/*.nfr`. Nothing is
installed into the running game's staged assets by this tool. The bank size is
an on-disk total, not a requirement to keep every texture resident in GPU RAM.

Reproduce the full private conversion:

```sh
python tools/build_feng_resources.py \
  --packages /workspace/port-research/frontend-flow \
  --inventory /workspace/port-research/frontend-flow/inventory.json \
  --globala /workspace/attachments/747309ca-6443-4119-8b61-2e36ee3bf586/GLOBAL-GLOBALA.BUN \
  --globalb /workspace/attachments/85875135-c339-4aea-9553-be7e652717b8/GLOBAL-GLOBALB.BUN \
  --frontb /workspace/port-research/v018-decoded/FRONTEND-FRONTB.BUN \
  --output /workspace/port-research/feng-resources-20261212/all-original
```

For a selected subset, repeat `--package MainMenu.fng` for each filename and
repeat `--extra-texture MAIN_ICON_CAREER` for each original runtime texture.
Existing identical output is reusable; differing existing output is preserved
and causes a failure rather than an overwrite.

Source-only validation is `python tests/test_feng_resources.py`. Its 15 tests
cover known Morton/channel ordering, rectangular tile boundaries, original
transparent RGB, every prefix truncation, invalid dimensions, malformed header
fields, CRC versus decoded-image digest corruption, complete-name hashing,
package request identity, explicit font/dynamic/missing state, conflicting versus
equivalent source candidates, wrong archive identity and preserved existing
output. No original assets are embedded in tests.

This work supplies exact original pixel inputs for a future original-layout
renderer. It does not establish font metrics, menu layout/animation fidelity,
scene rendering, a complete UI flow or hardware performance.

## Native borrowed texture view

`include/mw_feng_resource.h` and `source_bmw/mw_feng_resource.c` expose
`mw_feng_resource_open(MwFengTexture *out, const void *data, size_t bytes,
uint32_t expected_texture_key)`. This is a texture view, distinct from
`MwFengResource`, the original FNG resource-request view in `mw_feng_package.h`.
The headers compile together.

The caller supplies the nonzero texture key expected by its package binding.
The reader validates the complete header, exact dimensions and payload bounds,
version/layout, all reserved bytes, original GLOBALA/GLOBALB/FRONTB archive
identity and CRC. Bytewise integer reads support unaligned input. There is no
allocation, I/O, GPU access or render-state mutation. A false result leaves the
entire output unchanged. The caller retains immutable source bytes for the
view's lifetime.

The view exposes the original dimensions/key/alpha/blend metadata, the borrowed
GPU payload pointer and byte count, source archive enum and both stored SHA256
pointers. It does **not** decompress pixels or recompute the decoded RGBA digest
on the 3DS. Exhaustive decoded-pixel comparisons happen in the converter. CRC
detects accidental corruption; a source-hash label plus a repairable CRC is not
authentication and does not prove pixel provenance against malicious changes.
The reader scans the payload once for CRC and should be called at load time,
not on every render frame.

The native ASan/UBSan harness successfully opens all 121 converted originals,
checks returned metadata against the independent private conversion manifest,
and rejects all 4,530,304 prefix truncations. It also checks exact-size allocated
header prefixes, null arguments, unaligned input, expected-key mismatch,
dimension/length overflow declarations, CRC-valid source/reserved/field
corruption and unchanged outputs on failure. No runtime or asset-staging path
is changed by these tests.

```sh
python tools/verify_feng_resource.py \
  /workspace/port-research/feng-resources-20261212/all-original \
  --report /workspace/port-research/feng-resources-20261212/native-validation.json
```
