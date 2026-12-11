# Opening and starter car runtime audit

Rechecked on 11 December after splitting car body/owner profile diagnostics:
all five staged profiles again pass the ASan/UBSan 1,560-tick native fixture.
The memory-profile path separately rejects individually corrupted NBS/NVP
headers with distinct messages, then successfully executes the same fixture.
Private reports are under `driving-session/starter-cars-20261211` and
`driving-session/profile-diagnostics-20261211` in port-research. These checks
do not establish the cause of the user's console load failure.

December 2: the existing physical-key binding path successfully loads and
executes all five beginning player profiles against the current private staged
world. No runtime binding substitution or fallback was needed.

| Player profile | Physical key | Collision model key | Maximum speed in test (m/s) | Maximum displacement (m) |
| --- | --- | --- | ---: | ---: |
| Opening BMW `m3gtre46careerstart` | 39dae0f8 | cae3e635 | 23.60 | 43.54 |
| Cobalt SS `cobaltss` | 5a784095 | eb0f656f | 21.93 | 58.74 |
| Golf GTI `gti` | 79054b53 | dc7595e4 | 23.31 | 65.37 |
| Lexus IS300 `is300` | 5bff2fb0 | 62740760 | 23.46 | 63.31 |
| Fiat Punto `punto` | a6ee7a11 | 9e947d1e | 22.14 | 60.82 |

Each profile ran 1,560 ticks with strict warnings, ASan and UBSan using the
same scripted throttle/brake/steer/handbrake sequence at the actual opening
event spawn. Existing runtime checks cover actual terrain placement, preserved
state after rejected respawn, staged-world refresh, source story sabotage and
exactly one engine-blown event. The BMW reaches walls in this test; the other
cars do not. That difference is not itself a parity claim or collision failure.

The audit strengthened `tests/test_driving_app.c` to publish observed maximum
speed and displacement: previously successful ticks alone did not establish
that the selected car actually moved. `tools/verify_starter_car_runtime.py`
compiles that fixture once and executes all five selected profiles, requiring
meaningful speed and displacement rather than stationary success. Private full
report: `driving-session/starter-cars-suite-dec02/report.json` in port-research.

## Selection identity

`mw_driving_app_open` resolves physical keys through the sorted NDB1 binding
catalog, then validates actual runtime/body/owner packet identities. Physics
does not reuse BMW values for the four starters. The main opening selection
explicitly uses the separate M3GTRCAREERSTART physical key39dae0f8 before the
BMW loss. It must not be replaced with BMW's visual ecar4e085fb3 or the normal
factory BMW physical profile. That exact source preset distinction is retained.

Factory career reload selects the saved garage recipe's ecar through
`career_selected_recipe` and `source_physical_key`, rather than treating the
frontend vehicle key as a PVehicle key. The four starter ecars resolve to the
physical keys shown above. The existing camera packet covers all five visual
ecars and all80currently staged catalog models (separate source-camera audit).

## Remaining limits

These are native execution checks with source-bound profiles, not complete
original-game trajectory comparisons. Complete1:1handling still requires
matching original full update order, inputs, dynamic collisions and every
remaining vehicle behavior. The test does not certify emulator rendering,
console behavior, purchase/reload UI flow or exact original sound/materials.
Save/purchase integration is tested separately by the career/profile fixtures.
Upgraded presets remain deliberately gated until their original level blending
and visual recipes have a proven consumer.
