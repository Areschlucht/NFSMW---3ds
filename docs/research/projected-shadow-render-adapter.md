# Projected shadow GPU adapter

The later player integration and actual visibility checks are recorded in
`player-projected-shadow-runtime.md`; this document describes its adapter unit.

`mw_projected_shadow_render` consumes the bounded source producer's204vertices
and28strip ranges. This checkpoint is an SDK adapter, not proof that the
projected shadow is integrated into the application or matches final GameCube
pixels. The numeric producer and player binding must be validated separately.

The original SHADOWRAMP texture is selected by keyBADB4475/nameSHADOWRAMP from
the pinned supplied GLOBALB. Its8x8 decoded RGBA SHA256 is
`2e0d064907b94ffa153dab4585062bb4b7b47782a32853955ff85432c56e2eff`.
`build_shadow_ramp_texture.py` reuses the pinned CARSHADOW conversion path,
checking source metadata, independently decoded pixels, Tex3DS and independent
Morton/ABGR tiling. All256GPU bytes matched. Re-running the existing CARSHADOW
conversion after this refactor produced byte-identical native output.

The renderer owns cached linear vertex/index buffers and its texture. A
validation pass checks every range and coordinate before any buffer changes.
It then converts sourceXYZ to viewer(X,Z,-Y), applies the existing origin/scale
and V-axis adaptation, and applies the recovered source strip color conversion.
Independent strips become an ordered indexed triangle list, preserving odd/even
winding and primitive order. One GPU draw handles the common texture/color;
this avoids adding up to28separate submissions. There is no per-frame heap
allocation or large temporary vertex array on the ARM stack.

The draw uses the same source camera-centred sorting bias, reversed GEQUAL,
color-only writes, alpha blend and explicit GPU alpha restoration as the ambient
adapter. It borrows the existing main shader/attributes. Like that adapter, the
current linear-mag/nearest-min/clamp sampler transport is explicit; full source
sampler/pixel parity is not asserted. The owner must be written once per fenced
SYNCDRAW frame and closed only after the caller fences the GPU.

ASan/UBSan tests cover alternating strip winding, independent strip boundaries,
coordinate/UV/color conversion, source bias uniform transport, one-draw batching,
GPU dirty-bit restoration, malformed geometry preserving existing buffers,
empty output, loading failure and resource ownership. SDK calls are explicit
mocks in these host tests. The pinned real ARM SDK also compiled and linked the
adapter in the existing application; this is not an emulator visibility test.

Private texture output is under `projected-shadow/native-v1/`; original pixels
and native texture files are not included in Git. The asset stager admits the
ramp and source profile when their generated private files are present.
