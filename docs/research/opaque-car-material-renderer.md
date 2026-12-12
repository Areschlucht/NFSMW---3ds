# Opaque source car material GPU adapter

`mw_opaque_car_material_render` is a reusable PICA adapter for the recovered
ordinary car harmonic graph. It does not generate source lighting, invent an
environment texture, resolve missing paint materials, or connect itself to the
current application. Those source inputs and the main renderer's admission
remain the caller's work.

## Explicit input contract

The caller supplies linear flat triangle vertices: position, original source
normal, already adapted base UV and both complete source raster RGBA channels.
Each vertex is64bytes. Colors are actual source RGBA8 values converted to
float/255. Per-range inputs include actual position model-view and independent
source-normal inverse-transpose matrices, borrowed base/environment textures,
original packed RRGGBBAA K0/K1 cache words, the actual material-enabled flag and
the original texture blend/alpha-test modes.

Only source blend mode0 with alpha-test mode0 or2 is admitted. Unknown,
transparent and cutout modes are rejected before any GPU submission. In
particular, the base texture's alpha can be a reflection/specular mask: this
opaque path does not reinterpret it as car-body transparency. Final alpha is
written by the source graph while framebuffer RGB uses replacement blending.
The material-enabled flag controls K0/K1 exactly; it does not discard C1's RGB.

Source normal projection is `(0.5*Nx+0.5, -0.5*Ny+0.5)` after normalizing the
actual inverse-transpose transformed source normal. It is not a reflection
vector or a diffuse-light substitute. `environment_v_flip` explicitly adapts
the source image transport: false keeps the source coordinates; true maps
nativeV to1-sourceV. Native tiled rows matching the original image rows need
the latter; preflipped environment assets can use the former. Do not infer this
choice from a filename or texture-generator name. The caller must bind
the actual selected/generated source environment texture and its known row
convention.

Validation is bounded to262144vertices/256ranges and checks the whole list,
all color/geometry values, texture shapes, matrices, range bounds and source
material policy before GPU state changes. A valid output has RGBA8 and depth,
and is either240x400 or a256x512 parent R2T with the240x400 viewport. Sampling
the adapter's own transport while writing it is rejected. Caller storage must
remain valid and unchanged until its SYNCDRAW frame fence.

## GPU path and ordering

Open allocates one256x512 RGBA8 projection texture with a depth target and
loads the shader. It also requires a borrowed live2D neutral texture from the
caller. This SDK's `C3D_TexBind` dereferences its texture argument on units1/2
to check the type, so NULL is invalid there. Unused units1/2 bind that neutral
texture during the transport pass and neutral restoration. Close rebinds it
before freeing owned resources. It must remain valid until those SDK bindings
are replaced or `C3D_Fini` completes; this avoids leaving context pointers to
an already freed adapter texture. Unit0 can safely bind NULL.
Frame calls allocate nothing, read no files and perform no
CPU pixel readback. The caller owns the vertex array. The adapter has no large
per-frame temporary vertex buffers on the ARM stack.

First the complete admitted opaque geometry rasterizes C1 RGBA into the cached
target. Its projection coordinate uses dedicated TC0W and the240/256,400/512
crop. Base UV uses TC1; the source normal environment projection uses TC2.
The adapter then restores the caller's output and interleaves diffuse and
highlight submissions for each range in the original range order:

- Diffuse: `2 * base * C0`, opaque framebuffer replacement, reversed GEQUAL,
  color/depth writes; alpha is `clamp(2 * baseA * C0A)`.
- Highlights: additive RGB `4*A0*(C1rgb + env*(K0*C1a + K1*(1-C1a)))`, where
  `A0=baseA*C0A`, depth EQUAL/color-only and retained framebuffer alpha.

This is the source algebra mapped onto PICA TEV arithmetic. The source's
intermediate divide/rounding and PICA's normalized-byte operations differ.
The independent calibrated256-case channel/graph probe measured maximum
RGBA differences10/8/9/2levels, with mean RGB errors around1.2levels; these
numbers are not original-console pixel equality or a bound for all inputs.

Interleaving the two scene draws per range makes a later opaque range replace
an earlier complete material, avoiding accumulated earlier highlights across
coplanar material overlays. Overlapping coplanar primitives *within one range*
must still be split by the caller; repeated additive fragments do not reproduce
the source's single opaque primitive replacement. Ordinary nearest-surface
self-occlusion uses identical geometry, transforms and depth in all passes.
The adapter currently uses the application's two-sided culling convention;
complete source face/cull-state binding remains separate.

This decomposition is deliberately restricted to opaque materials. Transparent
surfaces need complete car color to be clamped before the source alpha blend;
directly adding highlights after translucent diffuse is not equivalent.

On success the output target/240x400 viewport are restored. Fragment lighting
and combiner-buffer updates are disabled, six TEV stages are reset, texture0
returns to texture*primary, unit0 is unbound, and units1/2 retain the live
neutral2D texture. The caller still
owns rebinding its program/attributes and subsequent depth/material policy.
`C3D_GetTexEnv` is reacquired whenever stages are changed after submitted draws,
so CPU stage restoration is marked for the following GPU upload.

## Verification

`python tests/test_opaque_car_material_render.py` runs ASan/UBSan boundary tests
with explicit SDK mocks. They cover resource failure cleanup, double-open,
whole-list rejection before draws, blend/alpha restrictions, invalid range,
matrix/normal/color guards, feedback rejection, ordered C1/diffuse/highlight
submissions, correct K0/K1 byte transport, material-enabled constants,
depth/blend/alpha-write policy, output viewport and GPU dirty-state restoration.
The mock enforces the real SDK's non-null live2D requirement on units1/2,
including prepass, restoration and close; invalid neutral textures fail before
resources are allocated or GPU submissions occur.
These are admission/lifetime/state tests, not GPU pixels.

`bash tools/build_opaque_car_material_sdk_check.sh` compiled and linked the real
module and shader against the pinned ARMv6k SDK. Its executable only opens and
closes the adapter; it contains no source game assets.

The separate `tools/opaque_car_normal_probe` ran the actual adapter in an
isolated Azahar session on display114. Eight synthetic cases with normals
-X,+X,-Y,+Y and both environment V conventions matched expected RGBA exactly.
The base and both source lighting channels isolate the actual sampled
environment color, verifying the shader, normalization, TC2/unit2 binding and
explicit V adaptation rather than just a CPU UV formula.

An additional actual-adapter case varies clipW over0.5,1,2,4 and C1 RGBA over
every triangle. All96000output pixels exactly match4times the corresponding
captured C1 RGB with opaque alpha255. The raw512-high transport framebuffer's
400-high viewport starts at row112, while the400-high output starts at0;
the verifier compares corresponding raster positions. All eight independently
computed source-input perspective-interpolated case centres also matched
exactly, checking source ownership rather than merely comparing two copies.
Readback occurs only in this diagnostic, after GPU fences.

Build/run verification sources:

```
bash tools/build_opaque_car_normal_probe.sh
python tools/opaque_car_normal_probe/verify.py PRIVATE_SD/opaque-normal-probe.raw --report REPORT
```

Private evidence is under
`/workspace/toolchains/azahar/state/opaque-normal-probe/` and
`/workspace/port-research/car-lighting-source/opaque-normal-verification.json`.
None of those captures or game-derived material/geometry data are Git inputs.
Main-application car integration, complete material coverage, hardware cost,
physical-console validation and full source visual parity remain separate.
