# PICA framebuffer-dependent visual lookup probe

PICA can evaluate the recovered GameCube visual-look curve responses without
general indirect texture sampling or CPU framebuffer readback. This is a
specific one-dimensional lighting-LUT adapter, not general GX emulation.

The GameCube effect's two curve responses depend on the same sampled I8 value.
The source treatment exporter provides one black response and one colour
response for each of the256 possible intensity bytes. Their source sampler,
lookup table and coordinate rules remain the original-visual-look module's
responsibility; this probe does not replace those rules with invented curves.

## Lookup mapping

Bind the intensity texture as a normal map, select its actual Z component with
`C3D_LightEnvBumpNormalZ(true)`, emit an identity normal quaternion, and use a
directional light `(0,0,1)`. Signed `GPU_LUTINPUT_LN` yields:

```
normalZ = I / 127.5 - 1
index = clamp(floor(normalZ * 128), -128, 127) & 255
      = (I - 128) & 255
```

All256 intensity bytes address distinct LUT entries. Set every interpolation
difference tozero: the remaining fractional index cannot interpolate into a
neighbouring entry. Independent reflection-red and reflection-green LUTs then
produce the black and colour response bytes in fragment-secondary R/G.

The isolated implementation zeros ambient/diffuse/specular0, sets material and
light specular1 towhite, disables geometric/spot/distance attenuation and
highlight clamping, and leaves distribution1 disabled. A third reflection LUT
provides a constant marker blue channel solely for capability validation.

The tested Azahar implementation decodes the12-bit LUT value using4095. The
probe centres each desired output byte's quantization interval, with4095 for
the maximum byte, and sets all difference bits tozero. This is validated in
the actual emulator GPU path; physical-console LUT quantization still needs
hardware validation before claiming byte-identical console output.

## Six-stage composition

`source/composite.c::compositor` maps the original five-stage source graph into
six PICA stages after scene/intensity sampling:

1. Retain I8 RGB; alpha is I8 alpha times source glow alpha, scaled2.
2. Interpolate sceneRGB and I8 RGB with the source desaturation constant.
3. Multiply by fragment-secondary red (black response); save RGB to the
   combiner buffer with `C3D_TexEnvBufUpdate(C3D_RGB,1<<2)`.
4. Interpolate source tint and retained alpha with secondary green (colour).
5. Add the saved black base. The combiner buffer's one-stage delay is respected.
6. Interpolate the summed result and saved base using original sceneRGB.

Later alpha stages retain the first stage's alpha. The framebuffer effect is
opaque replacement; the intensity-dependent output alpha is not an extra blend
with the old framebuffer. `GPU_PREVIOUS_BUFFER` is used only after its delayed
update becomes visible. The test vertex shader supplies identical TC0/TC1 and
the identity quaternion explicitly.

This lookup owns fragment lighting and all six TEV stages during its draw.
Consumers must unbind the lookup environment, restore the combiner-buffer update
mask and restore ordinary scene/UI TEV and light state before their next draw.
The capability probe checks lookup→neutral→lookup restoration byte-for-byte.

## Reproducible checks

Build the isolated capability executable using the same pinned SDK as the game:

```
bash tools/build_pica_visual_lut_probe.sh
bash tools/build_pica_visual_lut_probe.sh TARGET=pica-composite-probe \
  BUILD=build-composite CFILES=composite.c
```

The probe code is under `tools/pica_visual_lut_probe`; it is not included in the
game's CFILES list and contains no embedded original assets. Optional private
SD input `pica-source-responses.bin` contains five512-byte response packets.
The composite probe uses five524-byte packets:512 response bytes followed by
source desaturation/tint/glow RGBA constants. Original inputs remain private.

Actual isolated Azahar GPU checks covered all256 intensity values, independent
permuted output functions, neutral-state restoration and all five original
response profiles. Each source profile compared2048 rendered pixels; all
lookup outputs matched the requested bytes exactly. The tiny framebuffer
display-transfer layout is calibrated using an identically rendered neutral
pass; assertions still require coverage of every intensity byte, rather than
assuming a particular readback column corresponds to that byte.

```
python tools/pica_visual_lut_probe/verify.py PRIVATE_SD_DIRECTORY --report REPORT
python tools/pica_visual_lut_probe/verify_composite.py PRIVATE_SD_DIRECTORY --report REPORT
```

The complete six-stage graph compared10240 actual GPU pixels /40960 components
against `mw_original_visual_combine` using independently captured sampled
scene/intensity textures. Maximum observed differences were3 RGB levels and1
alpha level out of255, reflecting different PICA/GX combiner arithmetic. This
is not a byte-identical GX compositor. The original source curve responses
themselves remained exact in the lookup probe.

These tests do not establish original EFB copy filtering, scene capture order,
dynamic visual-look transitions, main-renderer integration, physical hardware
cost or whole-game visual parity. GPU readback occurs only in the verification
probe; the intended runtime lookup/composite needs no CPU framebuffer readback.

Private evidence lives in
`/workspace/port-research/visual-treatment/pica-reference/` as
`probe-verification.json` and `composite-verification.json`.

## GPU-only portrait copy and complete treatment

`mw_visual_treatment_apply` extends the proven lookup/compositor with two GPU
copy passes. It borrows the actual256x512 RGBA8 VRAM scene render texture,
whose active viewport is240x400 at physical(0,0). Open allocates two cached
256x512 VRAM intermediate textures/targets. The frame path allocates nothing
and performs no CPU framebuffer readback, pixel conversion or texture upload.

The original AA-disabled7-coefficient copy kernel collapses to adjacent
physical-X RGB weights12/64,26/64,12/64. PhysicalX corresponds to the logical
screen's vertical direction. PICA's closest normalized-byte gains are48/255,
104/255,48/255. Three narrow/wide geometry bands retain the original nearest
sample edge clamp; clamping only the vertices of a single large quad would
compress every sample coordinate. A second draw converts filtered RGB to
limited-range I8 using nearest PICA gains66/255,128/255,25/255 plus16/255,
replicating the result into all four channels. The final draw samples the
original unfiltered scene and this intensity texture through the tested
six-stage graph.

These gains map the original operations onto PICA arithmetic; they are not
byte-identical GX copy instructions. The isolated full-portrait probe compares
96000 actual GPU pixels, including black/white blocks, individual-channel
ramps, random colours and image edges, with the original AA-disabled,
rounded-I8 CPU reference. Source orientation matches every pixel exactly.
Maximum observed errors are2 RGB levels in the filtered copy,3 levels in I8,
and5/4/4 RGB plus2 alpha levels in the complete default-profile effect.
The private report is `pica-reference/fast-verification.json`.

```
bash tools/build_pica_visual_lut_probe.sh TARGET=pica-fast-probe BUILD=build-fast \
  'SOURCES=source ../../source_rockport' 'INCLUDES=../../include' \
  'CFILES=fast.c mw_visual_treatment.c' \
  'PICAFILES=probe.v.pica visual_treatment.v.pica visual_copy_filter.v.pica'
python tools/pica_visual_lut_probe/verify_fast.py PRIVATE_SD_DIRECTORY --report REPORT
```

This portrait test uses direct VRAM framebuffer dumps with explicit Morton
addressing, avoiding display-transfer layout as a pixel oracle. Readback is
confined to verification. Main-loop integration and emulator observations are
recorded in `original-look-runtime-integration.md`. Physical-console validation,
dynamic look transitions and the remaining source visual systems are still
needed before claiming complete original visual treatment or a locked frame rate.
