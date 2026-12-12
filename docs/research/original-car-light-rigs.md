# Original GC car shaper rigs and renderer branch correction

The older private `original-gc-car-base-state.json` captured a real three-light
GX branch but did not prove that ordinary cars select it. Its producer label
was also incorrect:8010A788 is `eEnvMap::UpdateCameras`, not a light producer.
The original ELF names this routine and the DOL consumes six environment-map
camera records. That earlier interpretation must not drive a replacement car
shader.

`Render eDataRender80116AC0` reads `BlendingMatrices` at+0x24. When absent,
80117108 forces the branch flag r29 tozero. The lit path then selects TEVmode2
at80117160..70 using its actual light material; only the other path reaches
`gx_Lighting8010A5A8` and three-light branch80117178..90. Exact ordinary-car
material input, reflection coordinates and dynamic context consumption still
need recovery. A fixed three-GX-light shader is not established by that branch.

## Actual source car rig producer

`CarRenderInfo802CC568..600` resets a dynamic light context, chooses real FE
garage rigs, then overrides that selection to `ShaperLightsCarsInGame8046134C`
when source game-flow state is6. It calls `elSetupLights800F99EC` with its car
position, identity transform and actual view. `elCloneLightContext800F9F64`
then prepares the actual transformed context. The source rig contains four
28-byte lights, a position vector and override count. `eDynamicLightContext`
has292bytes: colour matrix+4, direction matrix+68, light positions+132, eye
position+196, light count+212, sunlight intensity+216 and environment matrix+228.

`build_original_car_lights.py` executes the call-free original scalar rig
initializer80115AE0..62C8. Entry r15/r31 are80460000, r28 iszero, f30/f31 are1/0,
as established by the immediately preceding initializer. It captures all12
136-byte rigs without copying game instructions into runtime code. Private
NLR1 export is `/workspace/port-research/car-lighting-source/native-v1/car-light-rigs.nlr`.
The packet and manifest bind the source executable and constructor-code SHA256.

The actual initial CarsInGame directional slots1through3 use mode2, the
source's sun-relative spherical direction mode:

| Slot | Theta/Phi offsets | RGB | Scale |
| --- | --- | --- | --- |
| 1 |0/350|0.85/0.9/1|1.5|
| 2 |50/220|0/0.6/1|0.7|
| 3 |310/220|0.65/0.7/1|0.9|

These are authored original rig values, not final pixel lighting. Source slot0
iszero in this initial rig; it must not be reinterpreted as guessed ambient.
Subsequent overrides, weather and view inputs remain independent providers.

## Native data and numeric boundary

`mw_original_car_lights` admits the CRC-checked NLR1 packet and exposes typed
rig records. `mw_original_car_light_colours` ports original
elSetupLights800F9D10..64 and800F9DD4..9E04 color arithmetic: each source
RGBtimesScale, times255, then times the exact original float1/255. It preserves
those intermediate single-precision roundings instead of algebraically
cancelling255. The fourth output component iszero, matching source context
rows. It does not compute GPU ambient, source directions or material output.

`car_light_rig_reference.py` checks12rigs times32source/default and varied
numeric inputs:384bitwise comparisons against original instruction fragments,
zero mismatches. Parser ASan/UBSan tests cover all2208truncations, actual
CarsInGame selection, repaired-CRC invalid modes, NaNs, duplicate records,
unbounded names and unchanged outputs on invalid color inputs. Converted rigs
remain private and are not linked to the active renderer merely because their
numeric tests pass.

Remaining work includes the original sun-to-spherical mode2 direction
producer, live overrides, actual local/view context transforms, ordinary car
TEVmode2 material coefficients, gloss/environment routing and pixel comparison.
The source packet is intentionally not staged as an unused claim of rendered
lighting. Root owns the GPU integration after these consumers are established.
