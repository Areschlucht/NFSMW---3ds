# Initial original car sun-relative directions and harmonic material state

This continues the recovered CarsInGame rig described in
`original-car-light-rigs.md`. Its three active source slots all use mode2.
That mode derives spherical angles from the normalized authored sun direction,
adds each source Theta/Phi offset, converts back through original bSinCos, and
normalizes the final direction. The result is a world-space source-render
vector, not a guessed generic directional light.

`build_original_car_light_directions.py` executes the actual mathematical
instructions offline for the supplied MIDDAY/SUNSET SunInfo positions. It
executes source mode2 fragment800F9C40..9D0C, CartesianToSpherical800F9510,
SphericalToCartesian800F9420, original bATan/bASin/bSinCos and
bNormalize80060AC0. The reciprocal-square-root estimate uses the existing
checksum-pinned Dolphin offline adapter. No source instructions, reference
lookup implementation or emulator are included in the 3DS runtime.

The exporter independently executes the complete original
elSetupLights800F99EC with the actual CarsInGame constructor, no model transform,
identity view and source sun direction. All six full-call direction vectors
match the fragment-derived vectors exactly. The full call also supplies the
original three color rows. Current CarRenderInfo's mode2 directions do not use
camera-space rig modes; later camera/model context transforms remain separate.

Private output is
`/workspace/port-research/car-lighting-source/directions-v1/car-light-directions.nld`.
NLD1 has a96-byte source-bound header and two128-byte records,352bytes total.
Each stores its original SunInfo key/name, normalized source sun vector, three
source direction vectors and three four-component source color rows.
The native reader validates extent, CRC, name hashes, unit direction vectors,
finite colors and original zero fourth color components. Tests run under
ASan/UBSan and include every truncation and repaired-CRC semantic corruption.

Some original light-color components exceed1. For example, the first initial
CarsInGame source row reaches roughly1.5. Those are valid dynamic-context
inputs; clamping them directly into a vertex color would discard information
before the original material computation. These records are not a finished
three-diffuse-light replacement shader.

## Actual ordinary car harmonic shader

The original `eModelPixelShaderId` enum identifies:

| ID | Original mode |
| --- | --- |
|0|EPSHADER_WORLD|
|1|EPSHADER_WORLDREFLECT|
|2|EPSHADER_CARLIGHT_HARMONICS|
|3|EPSHADER_DYNAMICLIGHT|
|4|EPSHADER_LAYERED_SKY|

`capture_car_harmonics_gx.py` executes unchanged original `ps_Model8010D030`
with ID2 for156 previously source-executed material caches and both material
enable flag values. All312 cases submit six GX TEV stages at8010D42C..D6F8.
The private trace is
`/workspace/port-research/car-lighting-source/car-harmonics-gx.json`.
It captures actual GX arguments and packed material constants at the API
boundary; it does not claim that stubbed GX calls produced original pixels.

This graph uses texture0/base, projected texture1/reflection, two raster color
channels and material-cache packed words+0x48/+0x4C as K0/K1. Source
`epCalculateLocalDirectionalPOS16` at80109358 produces the harmonic vertex
channels; it is a separate2072-byte CPU stage with original quantized position,
normal, local light context and material cache inputs. Final reflection
coordinates, the two raster channels, actual material-enable flag and TEV
rounding still need active renderer consumers. A basic PICA texture-times-one
color pipeline cannot establish parity merely by loading these source inputs.

No app/stager/build changes are included here. Root owns integration once the
remaining ordinary-car material consumers and the available GPU representation
are established. Source packets remain private.
