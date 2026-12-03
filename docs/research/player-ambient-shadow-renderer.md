# Current player ambient-shadow renderer and bridge

`mw_ambient_shadow_render` submits the original ambient producer's admitted
three8-vertex triangle strips through the current vehicle shader. It owns one
cached original32x32 CARSHADOW texture and one1,152-byte linear24-NfsVertex
buffer. No substitute quad, generated shadow image or guessed ground plane is
used. Source-generated strip masks and packed RGBA determine submission.

The world source coordinates convert exactly once to viewerXYZ
`(sourceX,sourceZ,-sourceY)`, subtract the current viewer origin and multiply
the existing scene scale. The model uniform receives the camera view directly:
source producer positions already include their original world transform. UVs
retain the original grid's values with the existing NFM-to-PICA V=1-v transport
adaptation. The supplied vehicle attributes use their existing48-byte vertex
stride, position/normal/UV/color order and permutation0x3210. Unused normals
are explicitly unit-up because the main shader normalizes even when its
lighting setting is unlit(1,0).

The draw uses source alpha blending SRCALPHA/INVSRCALPHA, alpha test disabled,
GREATER depth test and color writes only. RGB treatment/grade stages remain the
caller's state. The current vehicle vertex shader outputs opaque alpha rather
than vertex alpha, so stage0 ALPHA temporarily uses Texture0 times the source
constant alpha, then restores Texture0 times PRIMARY_COLOR. The source constant
color is identical across the strip's vertices. No existing shader is changed.
The caller restores vehicle lighting and any following material/depth state.
Depth bias, complete original GX sampler policy and exact final GPU pixels are
separate original-state consumers; no invented depth/ground offset is added.

## Buffer and lifetime contract

Open is loading-only and imports the actual converted CARSHADOW texture. On
dimension, allocation or buffer admission failure it releases only candidate
resources and preserves the existing owner. The single linear buffer must be
written once per C3D_FRAME_SYNCDRAW frame, as in the current main loop. Multiple
actors in the same frame require separate owners/buffers; overwriting one GPU
buffer for several queued draws would race the GPU. Close requires a caller
GPU fence before freeing the cached texture/linear buffer. Vertex preparation
is bounded and transactional; invalid geometry causes no GPU calls.

## Thin player bridge

`mw_player_shadow_open(owner,ROOT)` loads ROOT/sun.nsu and
ROOT/shadow/carshadow.t3x. It selects the actual MIDDAY source record, with
automatic source sun/weather transitions left explicit as future work.
`mw_player_shadow_model(owner,id,actual_mesh_crc)` loads
ROOT/shadow-bounds/MODEL.nhb for the five currently admitted starter scenes.
Unsupported cars or CRC/parse errors disable drawing; another model's old
bounds are never reused for the new model. A candidate packet publishes only
after complete validation, with the older allocation retained safely until a
successful replacement or close.

Draw receives the actual admitted player MwDrivingApp and published view.
It copies the actual BND/model-offset render matrix translation to source car
position and clears the incoming matrix translation, following original
OnRender802D7138..716C. The verified default CarScaleMatrix identity and full
source inverse bind the two original shadow matrices. It uses source gameflow6,
the NHB source car-type ID, and original heliScale0.4300000071525574. The actual
normal visible render argument0 and DrawCarShadow default1 are the bridge's
declared call context; other view/owner conditions must not be inferred from
this default. Full original actor visibility is still the outer owner gate.

The bridge synchronously borrows only that actor's actual committed WCollider
terrain view, then runs the original collider leaf and numeric shadow producer
with a trial persistent WWorldPos. The first actual original center query must
hit before first-frame geometry is admitted. No extra query or manufactured
ground hit is inserted. Subsequent original misses can use a genuinely
established retained cached height, matching the source fallback policy.

The original WWorldPos starts with y_offset0.02500000037252903. Source actor
pointer changes and decreasing simulation ticks reset the candidate state;
main must also call `mw_player_shadow_reset` on explicit source respawn/reset.
Model changes reset that state. All CPU state, cached geometry and owner/tick
identity publish only after the renderer accepts the complete submission.
The SDK drawing functions do not report GPU completion: successful submission
is not a separate hardware-pixel or completed-fence assertion.

There is no per-frame heap allocation, texture/model reload or file I/O. Only
open/model changes read packets. The actual terrain view is borrowed for this
one synchronous call and must never survive advance/refresh/respawn/close.

## Original texture conversion

`build_carshadow_texture.py` pins supplied GLOBALB SHA256, selects actual
CARSHADOW keyE43D65FB, checks its32x32 RGBA SHA256 and original alpha-test/blend
metadata, and checks the independently retained decoded PNG against those
source pixels. Pinned Tex3DS outputs match all4,096 GPU bytes from the separate
Morton-tile/ABGR converter. Private output is
`/workspace/port-research/shadow-bounds/native-v1/carshadow.t3x`, with source
and native hashes in texture-manifest.json. No original texture is a Git input.
Native transport uses existing linear-mag/nearest-min filtering and clamped
edges; full original GX sampler recovery is not claimed.

## Validation and scope

ASan/UBSan renderer mocks check source strip indices, source-to-viewer/V mapping,
per-mask draw ranges, exact source alpha transport and stage restoration,
loading failure cleanup, single-buffer ownership and unchanged output on invalid
vertices. GPU and Tex3DS import are explicit mocks in those host tests. The
separate private texture converter validates the real source/Tex3DS bytes;
pinned ARM SDK compilation checks the actual interfaces.

Stage restoration must reacquire stage0 with `C3D_GetTexEnv` after submitting
the strips. Draw submission clears Citro3D's dirty flag; editing a previously
obtained stage pointer does not mark it dirty again. The initial integration
restored only the CPU structure, leaving the low shadow constant alpha active
on the following car draw and making its body translucent. The corrected
renderer marks the restoration for upload. The regression mock models separate
CPU/GPU stage state and dirty-bit consumption, then verifies that the next
vehicle submission receives primary-color alpha rather than shadow opacity.

The bridge sanitizer test uses the real private NSU/NHB packets and numeric
shadow producer, with explicit committed-app-view and GPU/import boundaries.
It checks all five model IDs, wrong scene CRC/unsupported model refusal,
first-ground-hit admission, disappearing source files after loading, source
tick rollback, explicit reset, unavailable terrain and failed draw admission
preserving all published CPU state. These are integration/lifetime checks,
not an original-gameplay recording or a hardware performance claim.

The current NHB selections retain their documented KIT00/LOD_B/provisional BMW
wheel limits. This supplies ambient CARSHADOW for the normal current player
path. It does not complete Keith collision-hull projection, all NPC/cinematic
owners, original full RideInfo/LOD selection, dynamic sun transitions, complete
car lighting or whole-game shadow parity.
