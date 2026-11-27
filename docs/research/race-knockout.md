# Original lap knockout consumer

`mw_race_knockout` closes a numeric rule gap for original race type 3 without
pretending an ordinary circuit finish implements lap knockout. Main does not
activate this mode yet: actual opponent admission, lap notifications, source
parameter binding and owner/event consumers remain required.

The source `Game_NotifyLapFinished` (`801C376C..801C3920`) first stores the actual
lap time, starts the following lap and recalculates rankings. Its type-3 branch
reads `GRaceParameters::GetKnockoutsPerLap` and `GetNumOpponents`. It counts **all
source roster entries** whose completed-lap counter is at least the lap just
finished. Selection triggers only when that count equals:

```
original_num_opponents - just_finished_lap * original_knockouts_per_lap + 1
```

The consumer then walks the complete original racer array in index order.
Every racer not already knocked out whose completed-lap counter is below that
lap gets an actual `Game_KnockoutRacer` actor request followed by its
`EKnockoutRacer` event. This is an equality test, not a greater-than test. The
code does not choose a guessed last-place distance or percentage; admitted lap
notifications and the complete source roster establish the crossing order.

`mw_race_knockout_plan` preserves that decision and ordered request list. It
requires explicit roster admission and source parameters. It grants no win,
reward, unlock or geometric lap notification. The sixteen-racer capacity is a
native storage bound, not an assertion about the original game roster size.

The separate `mw_race_knockout_apply` implements the original
`GRacerInfo::KnockOut` (`801A2498..801A24F8`) and all three actual `GTimer::Stop`
consumers. If the racer already finished racing, this is a no-op. Otherwise it
sets `mKnockedOut`, stops the race/lap/checkpoint timers in that order and requests
rank recalculation. Running timers use the original separately rounded
`total + (source_time - start)` operations; stopped timers keep their totals.
Actual simulation-time getter values are supplied in call order. Invalid native
numeric input rejects atomically rather than publishing a partial timer stop.

The matching private catalog resolves `race_bin_15/15_3_1_knockout` (`FB37E4ED`):
three laps, three original opponent references, and one knockout per lap. The
original `GetKnockoutsPerLap` reads Int32 field `181462DA`; its resolved value 1
comes from the event collection at private gameplay offset 1990540. The original
`GetNumOpponents` counts the `5839FA1A` collection array, whose actual event
references are `653C0870`, `20A03163`, `0CBDED38`. These bindings do not provide
their complete source AI, grid placement, actor lifecycle or per-frame ranks.

`tools/race_knockout_reference.py` executes 4096 unchanged complete
`Game_NotifyLapFinished` functions with explicit actual roster/getter/event
boundaries and captures the ordered knockout/event requests. Native thresholds,
completed counts and request indices match every call. Another 4096 unchanged
complete `GRacerInfo::KnockOut` functions execute the original timer Stop/GetTime
code and compare all modeled timer/state bits and rank-recalculation requests.
There are zero mismatches, with 513 knockout requests across 229 triggering lap
notifications. Evidence stays private at
`/workspace/port-research/race-knockout/verification.json`.

Host tests exercise the bin15 three-lap elimination sequence, the strict equality
condition, original roster order, finished-racer guard, all three timers,
incomplete admission, capacity and failed-operation rollback. Strict warnings,
ASan and UBSan pass. Full `Game_KnockoutRacer` notification/controller effects,
actor resolution failure handling, original AI and session/app activation are
explicit remaining integration work. Neither helper claims full race fidelity.
