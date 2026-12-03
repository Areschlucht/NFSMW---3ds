# Original GC ordinary-car harmonic raster channels

`mw_original_car_harmonic` ports the numeric vertex stage of
`epCalculateLocalDirectionalPOS1680109358`. It prepares source material/context
inputs once, then shades a supplied original packed position/normal into the
two RGBA8 raster channels consumed by the ordinary car's six-stage harmonic
TEV graph. This is a real source calculation, not a three-light diffuse or
generic reflection substitute.

## Input and integration contract

`mw_car_harmonic_prepare` takes the source material's first18cache floats and
material key, source dynamic light-context colour/direction matrices and eye
position, and explicit original parameters. It copies/precomputes these
inputs. No borrowed pointers remain in the prepared value.

`mw_car_harmonic_vertex` takes original `int16_t position[3]` and
`int8_t normal[3]`. The SDK setup8026B61C..63C establishes:

- GQR5 `0x0B070B07`: signed16positions scaled by1/2048.
- GQR7 `0x06060606`: signed8normals scaled by1/64.
- GQR6 `0x07040704`: unsigned8stores after scaling by128 and truncating/clamping.

The current normalized NFM positions cannot simply replace those raw inputs.
Fitted wheels additionally include source/export transforms. A sidecar must
bind the original geometry, expanded vertex ordering, per-part model transform,
normal source and selected material. Vertex deduplication across differing
materials is unsafe even when positions, UVs and normals coincide.

The output is exactly eight bytes: COLOR0 RGBA and COLOR1 RGBA. The original
sets COLOR0's red low bit as its cached-color dirty marker after the numeric
stores; the port preserves it. Feeding the results to the GPU requires
dividing channel bytes by255, not128. The128factor belongs to source storage,
and the original TEV graph applies its own scale factors afterward.

No allocations, file reads, model lookup or geometry mutation occur in the
numeric functions. Failed preparation or shading preserves the supplied output.
Source dynamic context type0 is supported; other context types reject.

## Preserved source operations

The port preserves the original paired arithmetic order, source reflection
terms, material powers/biases, float-bit/integer exponent construction, original
polynomial coefficients, estimate instructions, and final byte quantization.
It does not replace these with `powf`, a normalized Lambert shader or1/x.
`mw_gekko_reciprocal_estimate` supplies the exact functional reciprocal estimate;
the existing Gekko helper supplies reciprocal-square-root estimates.

Source initial parameters are light scale0.8, frontend specular scale18,
in-game specular scale1, alpha range0..1, no alpha override, and all four
diffuse/alpha/specular/environment switches enabled. The actual game-flow
state must be supplied. The source in-game white-paint adjustment applies the
original0.7factor for keys93C0EAF6 andD3A9E9FA. Parameters remain explicit source
observations; there is no new user-facing filter or material preference here.

The code preserves original single-precision multiply/add rounding and fused
operations. It intentionally does not emulate FPSCR exception flags. Final
nonfinite channel values reject instead of producing an unchecked byte cast.

## Verification

`car_harmonic_reference.py` executes the complete original2072-byte function
with source cache data, packed positions/normals, both authored sun-direction
profiles, varied eye positions, alpha override and channel switches. Its
bounded offline adapter models only the source-used quantization/instructions.
Gekko scalar single operations broadcast to both paired lanes, as documented
by the pinned Dolphin interpreter. Unused paired lanes may contain NaN/Inf;
they do not imply that a final channel was nonfinite.

All156source material caches times16cases give2496comparisons, zero differing
output bytes across both raster channels. The private report and portable
little-endian NHQ1 replay fixture are:

`/workspace/port-research/car-lighting-source/harmonic-verification.json`

`/workspace/port-research/car-lighting-source/harmonic-verification.nhq`

The replay fixture runs under ASan/UBSan and additionally verifies copied input
lifetime, unsupported context rejection, invalid cache/flags, unready shader
rejection and unchanged outputs on failure. The original executable and
derived fixture stay private.

## Remaining renderer work

Source local-context construction, actual geometry/material bindings,
normal-derived projected texture1 coordinates, both GPU raster channels and
the final six-stage harmonic composition must be connected by the application.
These numeric checks do not establish rendered car parity or hardware frame
time. The CPU implementation is a correctness baseline; GPU offload and
material-aware batching must retain the source inputs and channel semantics.
