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
attachment supplies a WCollider. The normal same-WUID body-first path shares
the physical collider, as established below. A flow6 NULL collider uses a
distinct original global query; callers must supply that provider instead of
passing the collider helper with invented triangles.

The two matrix inputs retain their original producers. OnRender802D7138..716C
copies the prepared render matrix's translation to source car position, then
zeros incoming matrix translation before CarRenderInfo.Render. The normal
position is therefore the actual BND/model-offset render origin, not a guessed
physics center. The separate hot-ride override802D7098..7100 is not supplied by
this default binding.

Render copies that incoming matrix, concatenates CarScaleMatrix804A6644 at
802CC478..88 and writes the actual source car position/w1. Its later
802CC89C..8B0 calls bInvertMatrix8005D5E4 and makes this full inverse the second
shadow matrix. This later assignment supersedes an earlier temporary copy.
CarScaleMatrix's original initializer802C773C..44 calls PSMTX44Identity; its
other writer is debug/tweak registration8020D374. A changed scale must supply
its actual value. `mw_original_ambient_shadow_default_scale` exposes only the
verified ordinary identity initialization.

`mw_original_ambient_shadow_bind_matrices` ports the concat/position binding and
the complete original C_MTX44Inverse8032A008 row-pivot algorithm. It preserves
separate rounded multiply/subtract elimination; a rigid transpose shortcut
does not match those instructions. Singular/invalid inputs preserve prior
matrix fields. The second transform acts on the absolute SunInfo shadow
position through bMulMatrix/eMulVector, including inverse translation. A
separate normalized light-minus-car vector controls grid expansion magnitude.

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

## Normal source collider ownership

RigidBody constructor8023323C..64 obtains its owning ISimable.GetWorldID through
virtual slotEC, then calls WCollider.Create(worldID,shape1,type0x1C,body exclusion).
DrawCar constructor8025F5D4..F8 obtains the same ISimable.GetWorldID slot; at
8025F680 it writes that ID to Pkt_Car_Open+8. CarRenderConn802D3E20 forwards the
packet ID to VehicleRenderConn.Load, which sets its WorldConn.Reference at
802D2360. OnLoaded802D2168..2190 calls WCollider.Create with this ID and binds
the result to CarRenderInfo+0x38.

Create802ECF3C first looks up that nonzero ID in the original WUID map through
802ECE74. A hit branches to802ED048: it increments the original reference
count and returns the existing pointer. It does not allocate another collider,
replace masks or rebuild a renderer-specific triangle list. Thus an already
admitted physical collider with the same original owner ID supplies the normal
render shadow's actual terrain. An absent/zero ID takes another path and must
not be silently equated with this shared-owner case.

`shadow_collider_owner_reference.py` executes the unchanged source ID getter,
WUID map lookup, Create hit and OnLoaded attachment prefix for256 nonzero owner
IDs. All256 bindings return the existing physical collider and change only its
retain count. Another256 cached attachments do not duplicate that retain or
modify physical cache bytes. Original static method/vtable evidence resolves
the PVehicle.ISimable slotEC to PhysicsObject.GetWorldID8022D91C. This establishes
the shared-owner constructor boundary, not the new-ID allocation or teardown.
Private report:
`/workspace/port-research/lighting-source/shadow-collider-owner-verification.json`.

## Validation and remaining work

128 whole original numeric producer calls matched bit-for-bit:273 captured
strips,1572 actual original collider/height queries and16 rejected vertices.
Cases cover yaw/tilt, distinct matrix inputs, source sun/default fallback,
frontend/live/other flows, type4, sloped/empty triangle sets, altitude fade,
texture absence, low16-bit counter wrap and row clipping. Private report:
`/workspace/port-research/lighting-source/ambient-verification.json`.

The ASan/UBSan fixture checks real collider height projection, source misses,
source state persistence, frontend no-query behavior, missing texture, invalid
input and a failure on the ninth query preserving all published state/geometry.

The source default scale initializer and256 complete matrix bindings/inverses
also match original instructions bit-for-bit, including pivot swaps, tilted
matrices, non-unit explicit scales and large world translations.

These establish the numeric producer, ordinary shadow matrix binding and
normal same-WUID shared collider attachment. Actual selected part/LOD bounds,
incoming body/animation render pose, cached-height construction, original GPU state and on-device pixels are
integration boundaries. Directional collision-hull SHADOWRAMP geometry,
projected object shadows and complete original lighting remain separate work.
