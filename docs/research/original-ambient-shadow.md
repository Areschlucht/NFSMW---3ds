# Original CARSHADOW geometry and ground projection

`mw_original_ambient_shadow` ports the numeric CARSHADOW path of
CarRenderInfo.DrawAmbientShadow802CFDBC. It constructs the original4x4 grid,
original UV progression, source light-dependent expansion, three8-vertex triangle
strips, ground heights, rejected-row suppression and packed color. It does not
replace the separate collision-hull SHADOWRAMP projection with a generic blob.

The numeric reference executes802CFE08..802D075C, skipping only outer callee-save
spill/restore. Matrix, normalization, face selection and height instructions run;
GPU submission is captured at typed exBeginStrip/exAddVertex/exAddColour/exAddUV/
exEndStrip calls. `memset` at the local temporary16-byte buffer is an explicit
standard-library boundary. No game geometry or world-height helper is mocked.
Paired-single instructions use the existing bounded offline reference model
(binary64 intermediates rounded to binary32); exact FMA ties, FPSCR and console
hardware behavior remain outside that model's evidence.

## Required original inputs

- Actual source CarRenderInfo bounds+0x84/+0x94, current source position, actual
  shadow matrix arguments r6 and r7, RideInfo car type ID, game-flow state,
  selected SunInfo and actual source texture availability.
- Persistent CarRenderInfo WWorldPos/cached height and shared shadow-manager
  altitude/ground plane. The constructor uses y_offset0.02500000037252903;
  the draw sets it to1.25 for its ground projection. First successful live
  flow6 center query supplies actual cached ground height and altitude.
- Actual source-ordered committed WCollider triangles. The module's collider
  helper ports original FindClosestFace80308560 and HeightAtPoint80308DA0.
  It preserves source low16-bit query counter, cached-face admission, valid
  bit, surface identity, source candidate ordering and attribute4 continuation.
  It does not invoke WWorldPos.Update or synthesize a fresh global height.

Source CarRenderInfo+0x38 initially holds NULL, then a later vehicle-render
attachment supplies a WCollider. Connecting the port's committed physical-body
triangle view must confirm that original ownership boundary. A flow6 NULL
collider uses a distinct original global query; callers must supply that
provider instead of passing the collider helper with invented triangles.

The two matrix inputs must retain their original producers. Render802CC52C
copies its incoming model matrix into the second shadow matrix and writes car
translation. The first is separately multiplied by constant804A6644 at
802CC478..88. The second transform acts on the absolute SunInfo shadow position
through bMulMatrix/eMulVector, including translation. A separate normalized
light-minus-car vector controls the grid expansion magnitude. Calling this
second matrix an inverse rotation would be an unsupported substitution.

## Bounds provenance

UpdateCarParts802C9734 calls bInitBoundingBox80060F80 on+0x84/+0x94. At
802C9B20..3C it obtains each admitted selected part model's bounds through
eModel.GetBoundingBox800F69A8 and unions them via bExpandBoundingBox80061074.
The solid getter800F6DDC copies minXYZ from header+0x20 and maxXYZ from+0x30.
The actual part/LOD table selection remains a caller responsibility. An NFM
normalization cube, collision BND box or exact vertex extents must not silently
substitute for these original stored model bounds.

## Source behavior retained

Flow6 runs a center query before calculating fade. Altitude0..8 maps linearly
through factor0.125; above8 is fully faded. Flow3 frontend rendering sets the
grid's worldZ to0 and does not perform terrain queries. Other admitted collider
flows query the source center and all16vertices, retaining source query/cache
order. A valid vertex farther than20 from the source center ground plane uses
the original fallback. A miss normally uses retained cached ground height;
source car type4 instead uses height-100, increments its row rejection count,
and omits a strip when the two adjoining rows exceed3 rejected vertices.

Source type4's ordinary global bounds factor is0.4300000071525574, followed by
the general1.05 margin. Its input remains explicit rather than hiding this
global as a universal physical size. This numeric type ID is not a newly
invented vehicle class.

Live opacity is25 times absolute model[10] times(1-altitude fade), truncated to
integer and clamped0..254. Flow3 frontend opacity is110. Packed color is
`(alpha << 24) | 0x808080`. CARSHADOW keyE43D65FB is the actual32x32 supplied
texture. Its original TextureInfo has alpha_test_mode2 and blend_mode1: original
alpha test is enabled only for mode1, and its blend is SRCALPHA/INVSRCALPHA with
depth writes disabled. Renderer state, depth bias and final pixels require their
separate original consumers; this module does not claim their parity.

The renderer receives positions in original source renderXYZ. Convert exactly
once to viewerXYZ `(sourceX,sourceZ,-sourceY)`, with the existing viewer origin
and scene scale. Admitted strip s uses indices
`[4s,4s+4,4s+1,4s+5,4s+2,4s+6,4s+3,4s+7]`.
No mesh/file loading, allocation, GPU state or unchecked terrain fallback is
performed per frame. The producer uses at most18queries. Borrowed terrain views
must be reacquired after physics advance/refresh/respawn/close.

On missing providers or malformed data the entire staged owner state and
geometry remain unchanged. Callbacks receive the trial WWorldPos and must avoid
publishing external mutable owner state. Genuine source query misses retain the
original fallback behavior; they are not classified as unavailable providers.

## Validation and remaining work

128 whole original numeric producer calls matched bit-for-bit:270 captured
strips,1572 actual original collider/height queries and16 rejected vertices.
Cases cover yaw/tilt, distinct matrix inputs, source sun/default fallback,
frontend/live/other flows, type4, sloped/empty triangle sets, altitude fade,
texture absence, low16-bit counter wrap and row clipping. Private report:
`/workspace/port-research/lighting-source/ambient-verification.json`.

The ASan/UBSan fixture checks real collider height projection, source misses,
source state persistence, frontend no-query behavior, missing texture, invalid
input and a failure on the ninth query preserving all published state/geometry.

These establish the numeric producer for explicit original inputs. Actual
selected part/LOD bounds, render-matrix construction, WCollider attachment,
cached-height construction, original GPU state and on-device pixels are
integration boundaries. Directional collision-hull SHADOWRAMP geometry,
projected object shadows and complete original lighting remain separate work.
