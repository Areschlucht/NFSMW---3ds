# Original frontend world harmonic light context

The frontend does not use the initial CarsInGame sun-relative light directions.
`CarRenderInfo802CC568..802CC600` selects these source shaper rigs:

| Source garage type | Source rig | Source address |
| --- | --- | --- |
| 1/default | QRace | 8046123C |
| 2 | Safehouse | 804612C4 |
| 3 | CShop | 804611B4 |
| 4 | BackRoom | 804610A4 |
| 5 | CarLot | 8046112C |

The same selector overrides every garage choice with CarsInGame8046134C when
the source game-flow state is6. Its actual call supplies no optional model
transform, `eMathIdentityMatrix80467088` as the default view matrix, and the
actual eView as the last argument. Twenty-one unchanged selector executions
cover source garage types0..6 and flows3,5,6.

## Why a static FE world bank is sufficient

All three active lights in all five initial FE rigs use source mode0. The
mode0 arm at800F9B60..9B7C passes `(Theta+180,90-Phi,1)` to the actual
`SphericalToCartesian800F9420`, followed later by source normalization.
It does not use the camera-relative mode1 transform or sun-relative mode2/3
arms. The producer computes a view inverse at entry, but the mode0 directions
do not consume it. Initial FE directions therefore do not depend on camera,
car position or authored sun. CarLot uses negative Theta values; this is kept
as its own source result. The other four initial FE contexts happen to match,
but their distinct source rig identities are retained.

`build_car_frontend_light_contexts.py` executes the real context reset and the
complete original `elSetupLights800F99EC` with constructor-captured source rigs.
Original spherical conversion, angle quantization/bSinCos, normalization and
color arithmetic execute offline. It does not derive light vectors with host
libm or reuse the ingame direction packet. The current32synthetic view/position
fixtures per garage give160complete producer calls and160actual reset calls;
all harmonic-consumed36floats plus type remain bit-identical within each rig.
Synthetic view matrices are varied source inputs, not a claim that the original
frontend camera lifecycle has been executed by this test.

The complete source world context has type0 and zero eye fields immediately
after reset/setup. The actual eye and model-local light directions belong to
the later `mw_car_harmonic_local_context` clone. Its caller must still supply
the actual source car/part matrix and source camera position, with frontend
eye-distance clamping enabled. The static bank does not replace that producer.

## Runtime packet and API

The private `NFL1` packet is976bytes: a96-byte header and five176-byte records.
Each source-garage record retains its exact rig address, colour16,
direction16, eye4 and type. The header pins the original DOL and existing NLR1
constructor packet identities. CRC, all source garage/address choices, reserved
bytes, finite values, unused zero lanes, source type0 and unit direction vectors
are checked before the bank is admitted. No runtime trigonometry is needed.

`mw_car_frontend_light_contexts_open` borrows the admitted packet;
`mw_car_frontend_light_context` returns the exact world context for source
garage types1..5. Current native platform indices0..3 must map to source garage
types1,2,3,5, as with the frontend environment-map selector. Unsupported types
reject without changing the caller's output. No ingame or unknown-rig fallback
is generated. The bank must remain alive while borrowed.

Private output:

```
/workspace/port-research/car-lighting-source/frontend-context-v1/
  frontend-light-contexts.nfl
  manifest.json
```

Runtime staging can use `car-lighting/frontend-light-contexts.nfl`. The packet
SHA256 is `90db38cc44c56db871a7c81cd60e4fe7978321a4b63056845b0c9de5ebc0b373`.
No original vectors, source trig table or original instructions are embedded in
the public runtime code; the generated packet stays private with other assets.

## Verification and limits

The exporter compares every native-record output byte with its complete
original-call capture. ASan/UBSan tests cover all976truncations, source-identity
and repaired-CRC semantic corruption, invalid selectors, null arguments and
unchanged outputs on failure. Strict host and pinned ARMv6k SDK syntax checks
cover the native reader. Original math runs in the existing bounded offline
Gekko reference model; these are source-execution comparisons rather than
original-console pixel captures.

This covers initial authored FE rigs only. Later debug/rig overrides, ingame
mode2, other world lighting, the asynchronous environment texture lifecycle,
material selection/dual raster channels and final GPU pixels remain separate
consumers. The main renderer owns their integration.

```sh
PYTHONPATH=tools:/workspace/toolchains/python-deps \
python tools/build_car_frontend_light_contexts.py \
  --dol PRIVATE/Speed.dol --rigs PRIVATE/car-light-rigs.nlr \
  --dolphin PRIVATE/dolphin-reference \
  --output PRIVATE/frontend-context-v1
python tests/test_car_frontend_light_context.py \
  PRIVATE/frontend-context-v1/frontend-light-contexts.nfl
```
