# Source part-header bounds for the current starter scenes

`build_shadow_bounds.py` exports actual original stored model-header bounds
for the explicit currently-rendered part sets of BMWM3GTRE46, COBALTSS, GTI,
IS300 and PUNTO. Each private `body.nhb` binds the actual colocated body.nfm
payload CRC, source geometry SHA256, scene.json SHA256, every selected source
model/header offset, raw header SHA256 and repeated part occurrences.

The exporter validates the candidate package against the existing original
archive manifest, matches each rendered scene part to its original model name
and source model offset where recorded, and reads minXYZ/header+0x20 and
maxXYZ/header+0x30. No vertex extrema, NFM normalization cube or collision BND
dimensions are substituted. Selected source tire/brake header boxes are unioned
directly; the export does not bake native wheel-mount placement into original
model headers.

Original UpdateCarParts802C9734 initializes CarRenderInfo bounds+0x84/+0x94
through bInitBoundingBox80060F80, then802C9B20..3C retrieves admitted model boxes
with eModel.GetBoundingBox800F69A8 and unions through bExpandBoundingBox80061074.
The solid getter800F6DDC copies exactly those stored header fields. Native
`mw_header_bounds_open` recomputes this same FLT_MAX/-FLT_MAX initialization and
strict less/greater union, preserving ties and signed zeros, and validates the
stored aggregate before publishing anything.

## Explicit selection scope

The current four starter scenes contain concrete KIT00/offlineLOD_B part lists.
The packet establishes the exact header union for those lists. It does not
establish original RideInfo factory-part selection, damaged/customized part
graphs, best available LOD selection, dynamic visibility or the full original
CarRenderInfo constructor. Those source selectors remain separate work.

BMW's current scene contains15 original body/glass/lamp/base models and four
native `PROVISIONAL_TIRE_*` instances. The original source build explicitly
loads `BMWM3GTRE46_KIT00_FRONT_TIRE_B` and reuses it through fit_bmw_wheels.
The exporter records that exact mapping, selects its raw original header once
with occurrence count4, and marks the packet's provisional-source flag. It does
not claim the fitted wheel placement or original factory tire selection is
recovered. Unknown provisional names/methods are rejected. This is visible in
the private manifest and native flags instead of being silently hidden.

## Runtime packet and binding

NHB1 version1 has a128-byte header and160-byte records, at most128 parts.
Header+16 is the admitted NFM payload CRC, +20 record count, +24 stride, +28
selection flags, +32/+44 source min/maxXYZ, +56 geometry SHA256 and +88 scene
metadata SHA256. Header+120 holds original source car type ID and +124 the
source CarTypeInfo bank CRC. Each record contains the original name, model/
header extents, min/maxXYZ, header SHA256, occurrences and explicit source-map
flag. Source floats remain little-endian numeric values; no pointers are saved.

`mw_header_bounds_open(out,packet,bytes,actual_mesh_asset_crc)` checks bounded
size, CRCs, scene identity, names, unique records, source extents, finite ordered
bounds, flags, car-type bounds and aggregate equality. On failure it preserves
the previous output. It borrows the packet and performs no allocation or I/O.
The renderer can copy the admitted source minima/maxima into the original
ambient-shadow input and pass the exposed `source_car_type`. A different scene
CRC requires regeneration rather than accepting stale model bounds.

Private outputs:

```
/workspace/port-research/shadow-bounds/native-v1/MODEL/body.nhb
/workspace/port-research/shadow-bounds/native-v1/MODEL/manifest.json
```

## Actual source car type and shadow call gate

CarRenderInfo constructor802C80B4 retains its RideInfo at+0x78. The first
RideInfo word is the original CarTypeInfo table index, which the constructor
uses to index the208-byte table. This is distinct from the usage enum at
CarTypeInfo+148. The existing original loader proof covers all84 rows of the
SHA-pinned GLOBALB_VM_NGC car-info bank. Exact starter indices are:

| Model | Original type ID | Unique original model headers |
| --- | ---: | ---: |
| BMWM3GTRE46 | 41 | 16 |
| COBALTSS | 68 | 22 |
| GTI | 62 | 24 |
| IS300 | 47 | 23 |
| PUNTO | 74 | 23 |

Type4 is COPHELI. That explains original heliScale0.4300000071525574 and its
special rejected-ground handling. None of the five starter cars uses type4.
The converter derives these IDs from source_car_usage's original table rows;
it does not infer them from display names or the native catalog order.

The immediate original AmbientShadow call gate inside CarRenderInfo.Render at
802CCB4C..64 requires DrawCarShadow80437304!=0 (initial1) and the caller's
stack+0xC integer argument==0. The comparison is saved at802CCA50..5C and the
shadow call is802CCB84. CarRenderConn.OnRender forwards its own integer argument
in that stack slot. This documents the actual predicate without inventing a
semantic name for that argument. Earlier visibility, actor admission and
render-path gates remain the outer owner responsibility. Separate Keith
projection adds further gates and is not supplied by these bounds packets.

## Verification

All five packets match108 executed original eModel/solid header getters and
131 executed original bExpandBoundingBox calls with zero mismatches.
The private proof is `shadow-bounds/native-v1/verification.json`.
ASan/UBSan tests cover all packet truncations, mismatched actual scene CRC,
repaired-CRC structural/semantic corruption, malformed names, duplicate models,
invalid source extents, NaNs/infinities, car-type/flag rejection and unchanged
previous output. The exporter also verifies source and native scene identities
before writing the packet. No game-derived output is a Git input.
