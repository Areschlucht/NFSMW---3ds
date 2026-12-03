# Original Rockport sky assets and initial draw passes

The flat clear color in the prototype was not an original sky render. All
necessary original midday dome geometry and textures are already among the
supplied assets. No additional upload or replacement sky artwork is required.

The previously source-verified world scene contains `SKYDOME` model `be43edbb`
in section2400 at stream offset323312, also section2100 at100467312. Its private
WSM has SHA256
`5023ea148efa967f5d8b888cb9f0c6589f0756c458bd7fc8a41008212ee49b43`.
It submits176triangles in15ordered descriptors, using135indexed vertices and
the actual midday cloud and cap texture references.

`GLOBAL\\DYNTEX.BIN` at ZZDATA1 offset266086400 supplies the original pixels.
The private decoded bank already contains these three texture inputs:

| Source hash | Original name | Size | Native GX format |
| --- | --- | --- | --- |
| `f43b323a` | SKY_MIDDAY_A_GRADIENT_A | 8×128 | RGBA8 |
| `94d70856` | SKY_MIDDAY_A_CLOUDS_A | 128×128 | RGBA8 |
| `de38d700` | SKY_MIDDAY_A_CAP_A | 128×64 | RGBA8 |

The source archive has other midday/sunset variants as well. Finding those
variants does not establish the scene/time/weather selector that uses them.

## Source rendering anchors

`NotifySkyLoader802d83bc` instantiates `SKYDOME` `be43edbb` and
`SKY_SPECULAR` `90f70174`. `InitSkyHash802d828c` requests the initial source
texture table. `ReplaceSkyTextures802d84e4` substitutes two dome materials for
each sky layer. `eRenderSky80104608` renders layers0through2 for normal player
views. `StuffSkyLayer802d8590` builds an identity matrix, translates it to the
actual camera position, and applies source per-layer scale. It does not bake
the mesh-header rotation into the draw matrix.

The initial source material table and scale for the first two layers are:

| Layer | Cloud material replacement | Cap material replacement | Scale |
| --- | --- | --- | --- |
| BLUE0 | gradient `f43b323a` | cap `de38d700` | 1.1f |
| CLOUDS1 | clouds `94d70856` | cap `de38d700` | 1.0f |

Source MainSkyScale `80437634` initially equals1. OVERCAST2 has its own0.8f
scale, rotation and null initial texture substitutions; its live producer is
not inferred from these defaults. `GetLayerMod802d8b30` combines the source
layer color table with weather supplied through the view. The initialized
RGB modulation is white; this is not proof of all later weather states.

Cloud sourceU coordinates range from−1to2.000244 and require wrapping. Cap
coordinates lie within0..1. Exact cap sampler boundary behavior remains
unrecovered. The source `eTimeOfDay` enum contains MIDDAY0 and SUNSET1; this
does not establish a continuous sun/moon day-night cycle.

## Conversion contract

`tools/build_original_sky.py` exports privately:

- `sky-blue.nfm` and `sky-clouds.nfm`, NFM1version2, each528expanded vertices,
  176triangles,15source-ordered batches and2textures.
- Matching32-byte NVO1 `.origin` files bound to each mesh CRC.
- Three shared RGBA8 `.t3x` textures and provenance `scene.json`.

The viewer transform is `(sourceX,sourceZ,−sourceY)`. Each mesh position is
normalized as `(viewerPosition−center)/halfExtent`. The supplied origin stores
center `[-0.03564453125,2198.5029907226562,−1.6318359375]` and halfExtent
`9685.0263671875`. Restore those coordinates before applying the source pass
scale and camera translation. The render projection needs to admit the
original dome extent; changing the mesh into a small invented dome is not
part of this exporter.

Original ordered triangles, UVs and vertexRGB remain represented. Source
world vertex alpha is a separate night value and is not substituted for sky
opacity. Texture alpha is retained. The source sky contains no normal stream;
the NFM unit normal is unused by the required unlit sky render. Shader color
and texture alpha must still reach the framebuffer. Depth writing must not
occlude the world drawn afterward.

The pinned SDK converter produces102400GPUtexturebytes. Every tiled texel is
independently compared against the repository's verified RGBA8 tiler. As in
other private conversions, pinned tex3ds canonicalizes RGB tozero when alpha
iszero; original source PNGs remain unchanged.

## Verification and limits

`tests/test_original_sky.py PRIVATE_OUTPUT ORIGINAL_STREAM SOURCE_WSM` compares
1056exported corners directly with the supplied original stream strips: UVs
exact, material ordering exact, RGB error below1e−7, and reconstructed
positions within1.5mm at the roughly10km dome extent. Both passes are admitted
by the actual native NFM reader under ASan/UBSan. Verification is retained
privately beside the converted assets.

These are source geometry/pixel conversion checks. Runtime depth, blending,
camera orientation and visual output require separate emulator/hardware
verification. Source sun flare/visibility, specular/reflection pass, live
weather modulation and overcast behavior remain separate consumers. This
work does not establish complete original atmosphere or lighting parity.

## Connected application

The streamed application now loads both NFM passes and their CRC-bound origin
records during initialization, before entering gameplay. The draw cancels the
camera translation while retaining its orientation, restores original geometry
coordinates and applies the source1.1/1.0 scales. A separate far projection
admits the actual dome extent without extending world visibility. Both layers
use unlit sourceRGB, texture alpha and color-only writes before the world pass.
Only adjacent same-material descriptors are merged: four sky draws total,
352triangles, preserving original primitive order. There is no sky file I/O or
allocation in the frame loop.

An isolated Azahar career resume admitted the saved upgraded Cobalt profile,
initialized the previously missing cold-resume camera and rendered the
original textured sky above Rockport. The trace reported a valid unblocked
world frame. This validates the connected render and asset loading path;
weather modulation, directional vehicle shadows and hardware frame time still
need their own implementations or measurements.
