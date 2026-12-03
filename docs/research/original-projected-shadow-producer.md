# Original GameCube projected car shadow

The actual entry is `DrawKeithProjShadow`802CF720 (1,692 bytes).
802CFA88 is an interior strip submission, not its entry. This module ports the
original numeric producer; it does not draw a flattened visible car model or
replace the original ambient layer with an invented stronger blob.

## Eligibility and the ordinary player

The caller802CCB4C..CBC8 requires DrawCarShadow, normal draw-argument0,
gameflow other than3, CarTypeInfo table ID other than4 (COPHELI), and
CarTypeInfo+0x94 usage other than2 (traffic). The entry rejects LOD>2.
Internal dshad80437608 initially1 must be enabled; terrain can reduce the
admitted hull to fewer than3 points, suppressing submission. These are
source gates, not a proof of final GPU visibility or every outer owner gate.

`capture_projected_shadow_gates.py` executes108 complete caller cases and all
five entry LOD branches, with zero mismatches. The actual current five starter
cars have CarTypeInfo usage0 and IDs41/68/62/47/74, so they pass this type gate.
Frontend flow3 retains ambient shadow and skips this projected layer.

**CarTypeInfo usage and CarRenderUsage are different enums.** The former
classifies racer0/cop1/traffic2. The latter is the RideInfo.Init argument:
Player0, RemotePlayer1, AIRacer2, AICop3, AITraffic4, AIHeli5 and NISCar6.
The native projected input's `usage` remains CarTypeInfo usage.

`projected_shadow_lod_reference.py` executes84 original RideInfo.Init field
prefixes, actual CarRenderInfo constructor copies, and five distance buckets
for each. DWARF1 resolves RideInfo+8/+C/+10/+14 to world/FE min/max LOD;
CarRenderInfo+1610/+1614 are its copied min/max. Ordinary Player0,
CarTypeInfo usage0, USER_SINGLE0 produces B1..B1 in both world and frontend,
and the source selector remains1 at every distance bucket. USER_SPLIT_SCREEN1
worldC2, NISCar6 worldA0 and traffic ranges are separate source cases.
Initialized source debug overrides are−1. This establishes the current normal
player's B1/B1 producer binding without inventing a best-available factory LOD.
It does not recover the complete factory part/load graph.

## Authored geometry and private profile

Original PointCloud804374F8 contains16 authored four-float points. The source
scales their XYZ by1.75,.75,1, transforms them with the actual car matrix, and
projects their XY along the selected SunInfo shadow vector. WCollider supplies
**world terrain**, not a vehicle collision-hull point cloud. Existing native
world terrain therefore supplies this provider; additional car hull assets
are not needed for this particular original outline.

`build_projected_shadow_profile.py` pins Speed.dol SHA256 and emits private
856-byte NKP1 data containing these points, dimensions, all257 original bATan
table entries and the exact outputs of original bSinCos(4000). The latter is
the only fixed angle requested by sh_Setup's low-elevation clamp. Native
`mw_original_projected_shadow_profile_open` checks bounded format, CRC, finite
inputs, monotonic atan values and fixed metadata before publishing. No game
point array or angle table is embedded in the committed producer source.

Private path: `projected-shadow/native-v1/projected-shadow.nkp`.

## Numeric pipeline and output

`mw_original_projected_shadow_produce` preserves source scalar/FMA ordering,
Gekko reciprocal-square-root estimate/refinement, original angular clamp,
point projection, monotone convex hull, exact committed-terrain queries,
plane-distance rejection, coarse/fine LOD branches, optional corner smoothing,
centre fill and softened edge strips. A bounded insertion sort replaces the
source qsort's pointer ordering; equal XY values are indistinguishable after
the height producer. Whole-source comparisons cover the resulting coordinates.

The producer consumes the **same preceding ambient owner's** WWorldPos and
plane. Its elevation_scale input is the actual ambient altitude fade, not
weather:0 below ground, altitude*.125 between0 and8, and1 above8. Source raw
opacity is trunc((1−fade)*27), clamped0..254. Original colour conversion and
psModulate scaling remain renderer consumers, exactly as with ambient strips.
The ambient layer's corresponding raw maximum is25; the projected layer adds
an authored directional outline rather than merely multiplying that opacity.

Input matrix/position are actual original source world quantities. Neither
normalized NFM centre/extent nor preview wheel fitting belongs in them.
`lod` and `source_part_lod` explicitly retain the selected versus minimum LOD
distinction that chooses per-vertex ground sampling and smoothing.

Output is at most204 contiguous sourceXYZ/UV vertices and28 triangle-strip
ranges with one common packed producer colour, plus counts/diagnostics. The
actual16-point hull and3x smoothing produce at most48 outline points; this
fits at most198 submitted vertices. No heap allocation, file access or retained
terrain pointer occurs per frame. State/output publish only on complete
success; a runtime GPU owner should similarly stage them until submission is
accepted. Renderer sampling, source depth bias and final PICA pixels are
separate consumers.

## Verification

`projected_shadow_reference.py` executes128 complete original DrawKeith calls,
including original sh_Setup, bATan/bSinCos, qsort/ch2d, convex terrain sampling,
smooth_shadow_corners and typed renderer submissions. Native comparisons
matched all1,405 strips,8,936 vertices/UVs/packed colours,702 terrain queries
and persistent WWorldPos bytes. Cases cover MIDDAY/SUNSET, low-sun clamping,
yaw/tilt, coarse/fine LOD, slopes and empty terrain.

The separate ASan/UBSan fixture covers private profile admission/truncations,
bounded output, real ground service, gate suppression and callback failure
with unchanged published state/output. Strict ARMv6k compilation passed.
These are source-defined input boundaries and numerical checks, not a complete
original-gameplay recording or a hardware performance claim. Private reports
are `producer-verification.json`, `gate-verification.json` and
`lod-verification.json` under `projected-shadow/native-v1/`.
