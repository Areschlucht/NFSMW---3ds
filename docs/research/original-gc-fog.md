# Original GC fog setup and active-data boundary

Missing distance fog must not automatically be called a fidelity defect. The
USA GameCube fog implementation depends on actual loaded REGION_FOG records or
an explicitly enabled source override. The current native scene has no admitted
source fog provider. Adding artist-selected haze would introduce another visual
approximation, rather than establish original behavior.

## Recovered original setup

`eSetupFog80108710` calls `RegionQuery::CalculateRegionInfo802C1640` with the
actual view, REGION_FOG1 and argument0. The debug type RegionQuery has five
float fields at0..16, packed distance color at20 and region pointer at24:
FogFalloff, FogFalloffX, FogFalloffY, DistFogStart and DistFogPower.

After the query, original8010873C..80108880 computes, in float32 order:

```
remaining = 1 - FogFalloff
power = DistFogPower * remaining
strength = power + power
if strength <= 1e-5:
    eFogParams.Intensity = 0
else:
    eFogParams.Start = 30 / strength
    eFogParams.End = 200 / strength
    eFogParams.Intensity = float(DistFogColour >> 24) * 1.5
    eFogParams.FalloffY = FogFalloffY
    eFogParams.FogColor.RGB = packed low, middle, high bytes
```

The inactive branch retains the other previous parameters. The active branch
retains the previous fourth color byte. DistFogStart and FogFalloffX are not
consumed by this particular setup subset. The module preserves these facts;
it does not replace them with a more conventional fog interpretation.

`eSetFogEnable80108894` constructs the actual GX call. The enabled path passes
type2, source Start, End, near1 and far=Intensity. Type2 is the SDK perspective
linear fog enum. Disabled arguments are type0, start0, end1, near0.1 and far1.
These are GX depth coefficient inputs, not verified direct eye-distance blend
settings. GPU depth mapping, GX fog coefficient quantization, range adjustment
and PICA fog LUT conversion require separate evidence before rendering parity
can be claimed.

`mw_original_fog_setup` and `mw_original_fog_gx` expose those exact numeric
boundaries without introducing a runtime fog renderer. Nonfinite/overflowing
inputs reject without changing outputs. The original source uses material and
texture gates as well: `eSetFogState8010895C` considers FogEnableState, texture
keys57A4740E/67688AB0 and blend mode. No global apply-to-everything assumption is
made. `eSetFogConstantZero80108558` and constant-color801085BC are separate
per-material fog-color commands, also not represented as a new global tint.

## Located source weather data

LoaderWeatherMan802C1224 consumes chunk00034250, version2, with164-byte generic
region records, endian-swapping the fields before AddRegion802C13CC. The supplied
archive contains a validated packet in ZZDATA1 part10 at local offset0052D800,
payload alignment0052D810 and record start0052D820. The source part SHA256 is
`f872c188463fe4b32c3efbc410ba128b079ed000f93eb3022684d65ddb91057b`.
This located packet contains61named BLOOM_CP/CT/TC records, all type8 REGION_BLOOM,
and zero type1 REGION_FOG records. Bloom records must not be reinterpreted as fog
volumes. The offline audit report retains names, counts and chunk SHA256.

Original FogControlOverRide80438AAC is initially0. Its debug override constants
include FogFalloff0.62, DistFogPower0.74, DistFogStart212 and RGB75/105/110. Those
values are not evidence that the debug override is enabled during gameplay and
must not be installed as invented default atmospheric settings.

The complete original CalculateRegionInfo routine was executed with an empty
REGION_FOG list. It returned five zero floats plus packed color80000000. Calling
the complete original eSetupFog with that list and zero prior parameters left
all fog parameters zero. This confirms the represented empty-list behavior;
it does not prove that every possible streaming or dynamic producer is absent
from the whole game. A future admitted source fog provider can use this module.

Horizon fog display-list generation80106E10, weather/sky layer modulation,
spatial region blend and live region-loader lifecycle are separate consumers.
Fog rendering should remain inactive in this checkpoint until an actual active
source provider and its GPU mapping are admitted.

## Verification

The standalone ASan/UBSan fixture covers active source formulas, color byte
ordering, inactive state preservation, aliases and invalid-input transactional
rejection. Run `python tests/test_original_fog.py`.

`tools/original_fog_reference.py` executes original instructions for512setup
cases and1024enabled/disabled GX argument cases, with zero bitwise mismatches.
It also executes the complete empty-list region query and setup functions.
Setup fragment comparisons begin after a typed RegionQuery result; GX
comparisons stop at the actual hardware-call boundary. No framebuffer match or
complete original atmosphere parity is claimed.

Private report: `/workspace/port-research/fog-source/fog-verification.json`.
Example private verification:

```
PYTHONPATH=tools:/workspace/toolchains/python-deps \
python tools/original_fog_reference.py --dol PRIVATE_SPEED_DOL \
  --weather-part PRIVATE_ZZDATA1_PART10 --output PRIVATE_REPORT_JSON
```
