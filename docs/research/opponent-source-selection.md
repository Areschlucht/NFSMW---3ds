# Original opponent performance selection

The ordinary career opponent rows genuinely leave PresetRide empty. They are
now represented as unresolved templates in NRO3 and receive their physical model
from the original performance-matching/random-selection system at race load.
No preset name, fixed car list or player car tier is substituted for that system.

## Actual source path and data

`Game_InitRacers`801C25EC reads componentwise maximum Performance from existing
player bodies. The current single-player native app has no upgrade purchases;
its stock physical key selects the exact source stock rating. Later upgrades
must supply their actual computed ratings to `mw_opponent_select` instead.

`Game_FindPerformanceCandidates`801C1D1C adds float0.20000000298023224 to each
rating and clamps to0..1. The original lower query is(0,0,0).
`Physics::Info::FindPerformanceCandidates`802272C4 visits the original cache in
order and admits intersecting stock/maximum ranges. The caller then filters
actual pvehicle RandomOpponent6DF0ABFE, swaps each slot against a random index
in the complete candidate range, and retains at most two types.
`Game_MaxUniqueOpponents`801C22CC literally returns2. Original racer initialization
cycles that chosen list across the original Opponents array, so three ordinary
opponents typically receive types A,B,A. This is not a Fisher-Yates shuffle.
Mixed fixed-preset/random arrays preserve that same source actor ordinal.

`GRacerInfo::CreateVehicle`801A1F0C first tries the actual preset, then its explicit
physical vehicle string, then this selected fallback physical key. Empty-preset
native assignments retain an empty preset string and record the actual physical
key; they do not pretend that a randomized car was an original preset.

`tools/build_opponent_performance.py` executes the unchanged original
Physics::Info::Init, PerfLevel::Analyze, PerfStats::Fetch, Rate and FindLimits
functions and their numeric callees against actual pinned attribute layouts.
It also executes the original PerformanceWeights startup slice; zero-initialized
BSS weights are insufficient. Source class hash traversal uses unchanged original
AddCollection/GetFirstCollection/GetNextCollection, initialized with the actual
class reserve and source collection-export insertion order.

The completed13,594,496instruction run produces44 cache entries and34 actual
RandomOpponent-enabled physical profiles. The38 player-usable frontend cars are
a different set and must not replace this pool. The raw normalization bounds are
0-to-100time1.5..11.5, top speed73.7432785..110.7420654m/s, handling36..100.

The endpoint producer boundary is explicit: original stock and maximum component
RefSpec endpoints are supplied from actual source arrays only when their actual
upgrade count is positive. Upgrade fractions are0 or1. Attribute construction/
lookup and allocator interfaces are fixture services; intermediate upgrade
blending and junkman packages are not implemented by this export. Paired-single
emulation has the existing FPSCR/subnormal/rare rounding-tie limitations.
Original instruction bytes are not modified or included in runtime assets.

Private source cache:
`/workspace/port-research/opponent-performance/native-v1/opponent-performance.nrs`
(2543bytes, SHA256
`ae7294a83caa62fdefc1c803973f8512e8cb8de1106ea78444a28d6394ff64b9`).
A second full original execution reproduced this packet byte for byte.

## Actual random seed and lifecycle

Original default data starts bDefaultSeed80415958 at12345678. Normal startup does
not leave that constant unchanged: InitializeEverything calls SeedRandomNumber
801FB3D0, obtains low32(OSGetTick), adds12345678 with32bit wrapping, and calls
bSetRandomSeed8005CC90. That setter stores the input and warms bRandom(1) once.
Joylog replay instead supplies the recorded raw seed from channel10.

`mw_opponent_seed_from_ticker` implements the normal policy using a real platform
tick supplied once by the caller. `mw_opponent_seed_reset` supplies the replay/QA
raw-seed policy, including the original warm-up. The caller retains state across
races. `mw_opponent_select` implements the original bRandom arithmetic, including
returning oldSeed modulo range before updating the seed. It commits seed and
results only on success. The native app's other random-consuming systems do not
yet establish the full original shared RNG call order; time-based selection can
therefore be faithful without reproducing a particular GameCube session's grid.

## Packet and application integration

NRO3 extends the existing source-bound packet with flag2 actor templates: real
opponent key, actual null source spawn, and no model/preset yet. Admission fails
until the completed source selection is bound. Fixed NRO1/NRO2 packets remain
compatible. `mw_race_ai_event_needs_selection` detects any unresolved actor,
`mw_opponent_select_stock_race` prepares source-ordered assignments, and
`mw_race_ai_bind_selection` borrows those completed assignments at a stable
address. The source packet itself remains immutable.

The all-career source export follows WorldRaces/BossRaces in all15 Blacklist bins
and preserves supported original P2P/circuit/knockout assignments:97 events,
229 actors,16600bytes. Other77 referenced events are explicitly excluded because
they use other source modes. This is source roster coverage, not proof that all
97 routes have complete map admission, original AI or full career scripting.

Private packet:
`/workspace/port-research/opening-opponents/native-career-v3/opening-opponents.nro`
SHA256`6b7b43dc8df5b4b355cba5720e3e14e2523e6fc35cfc85cb394634abbd8ed45e`.
The first-bin-only packet remains available in native-bin15-v3 for focused tests.

## Verification and limitations

`tools/verify_opponent_selection.py` executes the complete unchanged original
candidate/shuffle functions with the actual source cache and compares native
selected physical keys and final RNG state:303 selector cases and264 startup
normal/replay seeding cases pass with zero mismatches.

`tools/test_opponent_selection.sh` runs ASan/UBSan checks for all four actual
starter stock profiles across the three first-bin ordinary events. It verifies
original actor order, repeatable seeds, genuine model identities, source list
cycling, rejection of unbound/forged assignments, source road-guide construction,
required model admissions and rank refusal before successful motion or after a
failed callback. CRC-valid malformed cache packets preserve old loaded state.
Native AI driving, grid placement for null source spawn refs, car customization
and the main player's original physics integration remain separate tasks.
