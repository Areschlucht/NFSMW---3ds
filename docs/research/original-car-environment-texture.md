# Ordinary GC car environment texture

The ordinary `EPSHADER_CARLIGHT_HARMONICS` path's TEXMAP1 is the generated **SphereMap**, or an explicit frontend car-select texture override. It is not the separately named 32×32 SpecularMap. The distinction matters: replacing the texture with a lights-only lookup or a static sky image does not reproduce the original ordinary car material.

## Binding and projection

`eDataRender::Render` at 80117138 first reads `pTextureInfoCarSelectEnvMap` (8041AC48). If non-null, it binds that texture to texture unit 1. Otherwise 80117150–5C loads the pointer at 80468128 and passes it to `eSetTexture` (8026BF68) with unit 1. Debug type information places `cSphereMap::sphereTexture` at +0xD8; the global `SphereMap` is 80468050. Its sum is exactly 80468128.

For ordinary geometry without blending matrices, 80116CFC–D28 loads the inverse transpose of the actual model-view matrix as TEXMTX1 (0x21), and `g_ScreenPositionMatrix` (8046BA14) as DTTMTX1 (0x43). The harmonic shader sets texgen 1's source to NORMAL with normalization enabled. `eExStartup` 80103390–3D4 constructs the postmatrix using scale (0.5,−0.5,0), translation (0.5,0.5,1), and concat(translation,scale). Thus the source lookup is `(0.5*n_view.x+0.5, −0.5*n_view.y+0.5)` with q=1 after normalizing the inverse-transpose transformed normal. It is not an eye-reflection-vector lookup. Source normals and actual per-part transforms remain required.

## Actual texture producer

`cSphereMap` constructor 80107160 sets sphere dimensions 128×128, GX format 4 (RGB565), tessellation 30, cube-face size 64, and face range [0,6). `Init` 80107328 allocates six cube buffers and the sphere target. `BuildSphereMap` 801075DC passes the six cube textures and its generated sphere display list to `genSphereMap` 80107AD8, which renders the conversion and copies the result to the sphere texture.

`eInitEnvMap` 8010A6CC initializes six cube views (view IDs 16–21 and render targets 10–15). `eEnvMap::UpdateCameras` 8010A788 updates those view cameras; it is not the harmonic light producer. The environment part of `eDisplayFrame`, including 800FF4C0–574, renders selected cube faces. With `EnableMinimalEnvMap` (8041AC68) equal to its initialized value zero, each face includes `eRenderSky` (80104608) and `GrandSceneryCullInfo::StuffScenery` (802BF954). The loop also includes dynamic lights, flares, cars, command rendering, and the face-buffer copy. It then invokes `BuildSphereMap`. Face scheduling uses `EnableEnvMapFacesNum`/`EnableEnvMapFaces` at 8041B2D8/8041B2E0. The source therefore captures scene content, rather than merely evaluating three lights in normal space.

Frontend override `EnvMapTextureLoadedCallback` 800FEAE4 formats `%s_%s`, using the actual frontend garage prefix and literal `CARSELECTENVMAP`, looks up its original texture, and stores the result in 8041AC48. `eInitFEEnvMapPlat` 800FEB64 initiates that asset load. Selecting the original garage's texture can reproduce this frontend branch without inventing a generic sky fallback; the actual current garage selector still needs binding.

## Separate SpecularMap

The global `SpecularMap` at 804661C8 is a different `cSpecularMap` object. Constructor 801082D8 sets 32×32 targets. `SetScreenBuffers` maps its two buffers to player specular targets; `StuffSpecular` 802D8848 draws the original SKY_SPECULAR geometry for player views. These facts do not override the ordinary texture binding above.

## Reproducible evidence and remaining work

`tools/capture_car_environment_binding.py` verifies original executable identity and corresponding debug symbols, then records exact instruction ranges, code hashes, source initialized options, and frontend suffix into a private JSON report. Its output is static source evidence, not a GPU pixel validation. Capstone's labels for Gekko paired-single instructions are explicitly not a numeric reference.

The harmonic vertex-channel producer is separately verified against original instructions, but that alone does not provide complete visible material fidelity. A faithful ordinary renderer still needs both raster RGBA channels, the six-stage material graph and its source constants, this normal projection, and actual selected/generated texture1 pixels. Full ingame environment capture and cube-to-sphere pixel conversion have not been ported or validated by this module. No static sky or lights-only replacement is represented as equivalent.
