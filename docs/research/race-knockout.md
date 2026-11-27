# Original lap knockout consumer

`mw_race_knockout` closes a numeric rule gap for original race type 3 without
pretending an ordinary circuit finish implements lap knockout. Its session and
playable-controller integration now supports admitted type-3 events explicitly;
native application/actor consumers must still satisfy the contracts below.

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

## Source parameter pack and native controller integration

`tools/build_race_knockout.py` exports NKP1 with twenty actual source event rows,
their original lap count, knockout count and exact original opponent-reference
order. The template without an actual opponent array is explicitly unavailable.
The 1728-byte private pack is
`/workspace/port-research/race-knockout/knockout.nkp`, SHA256
`f486eee0cb2b2de32b91508180155f3e185ae6a60f40dab7c97e0fbd7c50e504`.
The bounded reader checks source identities, CRC, sort order, scalar ranges,
unused fields and original actor keys before exposing a parameter row. Loading
this pack does not unlock the event or replace render/collision admission.

Use `mw_playable_race_prepare_knockout` with the actual source parameters. The
normal preparation API retains its explicit P2P/circuit-only scope. Before GO,
register `MwRaceKnockoutParticipant` through
`mw_race_session_knockout_admit`: player at index0 with source key0, then all
actual NPCs in source Opponents array order. Every model/actor must be admitted;
its actual actor handle, progress pointer and knockout-flag pointer remain bound
for the session lifetime. A different pointer cannot masquerade as the same
admitted actor later. Start rejects a missing roster.

Each actual player or NPC lap notification must call
`mw_playable_race_knockout_lap` **in chronological crossing order**, with the
complete authoritative roster at that instant. This does not generate missing
notifications or infer who crossed first from final positions. A caller that
advances multiple racers through a lap then submits one merged end-of-frame
snapshot has lost needed chronology and cannot claim original selection.

Player lap crossings stop the playable race timer at the interpolated crossing
and enter `MW_PLAYABLE_KNOCKOUT_PENDING` / `MW_SESSION_KNOCKOUT_PENDING`. An
ordinary lap reports `MW_RACE_LAP`; the final geometric finish instead reports
`MW_RACE_FINISH_PENDING`. The update sets `knockout_pending`, preserves its
crossing fraction, and never reports a completed player win at this stage.
After source elimination commands commit, nonfinal laps resume; a final finish
requires exactly one surviving admitted racer. Eliminated players enter the
explicit knocked-out phases with their progress stopped and no finished flag.

The lap API batches actual ordered effect requests through begin/apply/commit/
abort hooks. Bound native progress and knockout flags publish only after every
request succeeds. Rejected batches restore all those bindings, while abort must
restore external motion, audio/event and timer effects staged by the caller.
This matters when a later command rejects after an earlier actor was stopped.

`mw_race_ai_knockout` supplies a concrete native NPC consumer: active admitted
actors stop motion and progress clocks, then cease AI step work and are excluded
from native rank calculation. Finished racers retain the original no-op guard.
It does not supply the missing original AI or simulate original body/controller
messages. Player input/body control and actual original event dispatch remain
application consumers; no UI success or timer submission is fabricated.

`tests/test_knockout_session.py` runs a complete three-lap survivor case and a
player-elimination case through the actual native playable/session/AI structs,
source timer-stop helper and NPC knockout consumer. It checks real motion/clock
freezing, final settlement, source actor binding, missing-model admission,
failed-batch rollback and eliminated-racer rank/step exclusion. All twenty NKP1
rows are decoded, the exact bin15 source values are checked, and every single
byte corruption in the private pack rejects without altering its output view.
ASan/UBSan pass. Existing native AI regressions still pass five opening events,
seven source models and bounded forty-second driving runs. These results do not
prove full original race AI, chronological application scheduling, source world
physics or whole-game fidelity.
