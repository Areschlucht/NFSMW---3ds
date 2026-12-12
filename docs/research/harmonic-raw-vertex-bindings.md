# Original packed harmonic inputs bound to current car meshes

`build_harmonic_raw_vertices.py` exports original packed position/normal inputs
for the current expanded BMW and four starter NFM meshes. It reads S16position
and S8normal bytes directly from original geometry arrays. It never rounds
normalized NFM positions or fitted wheel vertices to invent source integers.
The shader consumes those integers with original GQR5scale11 and GQR7scale6.

Private outputs are in
`/workspace/port-research/car-lighting-source/raw-vertices-v2/CAR/body.nhr`.
The current source geometry, NFM and wheel rig remain untouched.

| Car | Expanded corners |
| --- | ---: |
| BMWM3GTRE46 |23112|
| COBALTSS |21573|
| GTI |20952|
| IS300 |20418|
| PUNTO |22368|
| Total |108423|

The exporter recreates each existing mesh's part selection, triangle/corner
order, texture/wheel batches, normalization and normal orientation. It compares
the actual current NFM position/normal/UV bytes for every corner. The raw
integers remain in their original part frame, accompanied by the current part
adapter matrix. Geometry/source-header matrices are retained for audit and are
not applied a second time to existing art.

BMW wheel adapter matrices explicitly retain the prior provisional arch fits.
Starter wheel/brake adapters use the original supplied TireOffsets, with the
same existing per-side orientation. These matrices document current renderer
assembly; they do not prove the complete original hub/tire/FE transform system.
The caller must compose each part's actual animated/model transform and clone
the source local light context before shading its untransformed raw integers.

## NHR1 layout

The default exporter preserves this format byte-for-byte. The optional NHR2
format also retains the original compiled `eStripEntry.Flags` in the same
32-byte record; see `harmonic-runtime-inputs.md` for its exact layout and tests.

All scalar fields are little-endian. The fixed header is160bytes:

| Offset | Value |
| --- | --- |
|0|NHR1 magic|
|4|version1|
|8|total bytes|
|12|CRC32 of bytes16throughEOF|
|16|expanded vertex count|
|20|part count|
|24/28|part stride256 / vertex stride32|
|32/36|part table / vertex table offsets|
|40|bound NFM payload CRC|
|44..63|zero reserved|
|64..95|original geometry SHA256|
|96..127|current NFM SHA256|
|128..159|current wheel rig SHA256|

Each256-byte part record is `<48s4I16f16d`: original source part name;
original model chunk offset and byte extent; wheel group; adapter flags;
original source-header matrix16float32; current adapter matrix16float64.
Matrices are row-vector source XYZ with translation at indices12/13/14.
Adapter flags0meanstatic identity,1meanexisting TireOffsets attachment,
2meanexisting provisional BMW arch attachment. The instance name and complete
raw strip/descriptor provenance remain in the private manifest.

Each32-byte expanded vertex record is `<3h3bBH2I6H`:

- Raw original S16positionXYZ, raw original S8normalXYZ, zero byte.
- Part indexu16; selected material keyu32; original geometry material keyu32.
- Sixu16values: original position index, normal index, COLOR0 index,
  COLOR1 index, UV index, descriptor flags plus format shifted8bits.

The original canonical BMW CARSKIN replacement with METPAINTSILVER is retained
from existing source proof. Starter CARSKIN rows have selected material key0:
their actual paint/material selector is unresolved, so this exporter does not
invent a substitution from the prototype white paint preview. All nonzero
selected material keys resolve in the recovered156-record original cache.

The original COLOR0/COLOR1 indices are retained. Across these108423corners
they are equal, and no `(part,originalMaterial,COLOR0index)` alias refers to
different raw position/normal indices. Current global NFM vertex deduplication
can still merge different part/material lighting inputs; consume this expanded
mapping before any material-aware deduplication.

## Verification

```
python tests/test_harmonic_raw_vertices.py PRIVATE_OUTPUT STAGE CANDIDATES BMW_GEOMETRY
```

The independent artifact check compares all raw position/normal integer copies
against the original source arrays and verifies source/NFM/rig SHA bindings.
The C fixture admits the actual current NFM through `nfs_scene_decode` under
ASan/UBSan, reconstructs all position/normal fields from packed source integers,
part adapter matrices and retained normalization, and requires bitwise matches
for all108423corners. Export-time UV comparisons are bitwise as well.
The private proof is `raw-vertices-v2/verification.json`.

These are geometry and binding checks. They do not prove final harmonic
channels, reflected UVs, actual material-enable flags, GPU output or hardware
cost. No main, runtime GPU layout, SDK build or staging changes are included.
