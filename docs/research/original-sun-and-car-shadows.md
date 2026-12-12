# Authored sun records and original car shadow direction

The original USA GameCube executable selects authored `MIDDAY` or `SUNSET`
SunInfo. `SetCurrentSunInfo800FDA3C` hashes those actual strings and calls the
record selector800FD900. `GetCurrentTimeOfDay8030B15C` reads the current state.
`TickOverTimeOfday8030B168` and `SetCurrentTimeOfDay8030B19C` are empty return
functions in this executable. This evidence supports matching authored lighting
states; it does not establish a moving astronomical sun/moon or day/night cycle.

The supplied ZZDATA1 contains the five-record SunInfo chunk0x34202 at archive
offset270038408 (part09 local0x587588). `LoaderSun800FD778` uses records272bytes
long, version/type2, source name hash at+4, name at+8, sun position at+0x20 and
shadow light position at+0x2C. MIDDAY is `(5300,-3550,3000)` and SUNSET is
`(4500,-300,1700)` for both positions in the supplied records. Other authored
records are PARKLAND, PROTOTYPE and E3DEMO. Coordinates remain original render
XYZ; viewerXYZ is `(sourceX,sourceZ,-sourceY)`.

`build_original_sun.py` pins the part and DOL SHA256, validates original strings,
record hashes and finite values, and emits the416-byte NSU1 packet. It retains
all five authored records with original chunk/DOL SHA provenance; no parameters
are guessed. Its private output is
`/workspace/port-research/lighting-source/native-v1/sun.nsu`.

`mw_original_sun_shadow_direction` ports the direction subset of
`DrawAmbientShadow802D0014..0074`: subtract the car's source position from the
selected authored shadow light position and apply original
`bNormalize80060AC0`. The implementation preserves fused operations, Gekko
reciprocal-square-root estimate, two refinements, the original small-length
threshold, division order and zero-length `(1,0,0)` result. It rejects invalid
inputs without changing outputs. This explains how the observed shadow can
depend on the light direction and car location. It is not the final projected
shadow geometry or complete vehicle lighting.

## Original shadow art and geometry

CarRenderInfo802C8434..844C hashes `CARSHADOW` (literal8040AA08) and stores the
texture at object+0xC4. The following802C8454..8468 loads SHADOWRAMP keyBADB4475
into+0xC8. Existing privately decoded original textures are:

- CARSHADOW keyE43D65FB,32x32,
  `/workspace/port-research/shared-textures/globalb/093_CARSHADOW.png`.
- SHADOWRAMP keyBADB4475,8x8,
  `/workspace/port-research/shared-textures/globalb/078_SHADOWRAMP.png`.

DrawAmbientShadow802D0670 consumes+0xC4 and emits actual textured strips using
exBeginStrip8010E928/exAddVertex8010E908/exAddColour8010E8C8/exAddUV8010E8E8.
DrawKeithProjShadow starts at802CF720 and consumes+0xC8;802CFA88 is an
interior strip-draw address. Its base outline is the authored16-point
PointCloud804374F8, scaled by the source dimensions and actual car matrix.
It projects along the selected source light direction and uses the world
terrain collider in convex_hull802CEEBC, followed by
smooth_shadow_corners802CF220. It is not a silhouette extracted from the car's
collision mesh. The source entry/caller gates admit near-LOD stock player
cars in gameflow6 while excluding frontend flow3, traffic usage2 and the
helicopter type4. Complete source-executed gate/geometry validation is still
needed before runtime integration. Those providers,
ground sampling, altitude/edge fading, strip clipping and draw-state consumers
still need ports before claiming original shadow rendering. A generic flattened
car mesh or blob would not reproduce that source system.

## Separate car lighting boundary

The retained first-lit-channel evidence describes a three-light GX branch;
its ordinary-car applicability was not established. It requires the render
branch's blending-matrix predicate. Original8010A788 is
`eEnvMap::UpdateCameras`, not the light-array producer claimed by that older
evidence. Source `CarRenderInfo802CC568..600` selects real shaper rigs and calls
`elSetupLights800F99EC` to populate its dynamic context. SunInfo is not a
substitute for those complete light/color inputs. `elSetupLights` includes modes
that reference WorldLightDirectionVector8041A678, itself normalized from the
selected authored sun at800FDA04..24. Remaining shaper-rig color/ambient,
view transforms, local lighting and material consumers remain unported here.
This module deliberately does not install a guessed fixed diffuse light.

## Validation

`sun_shadow_reference.py` executes the original direction fragment, vector copy
and bNormalize instructions, using the checksum-pinned Dolphin estimate as the
offline frsqrte reference. Five profiles times128positions produced640 bitwise
matches, including five exact zero-length cases. The native parser/sanitizer
fixture checks all truncations, malformed repaired-CRC records, duplicate keys,
NaNs, original profile selection and unchanged outputs on invalid input.

The private proof report is
`/workspace/port-research/lighting-source/native-v1/direction-verification.json`.
These are source-data/numeric checks. No rendered shadow, hardware cost or
whole-game lighting parity is claimed.
