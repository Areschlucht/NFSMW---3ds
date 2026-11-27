# Original post-race activity chains

`PostRaceActivity` is original VLT field64273C71, confirmed by the original debug
ELF's reflected field name. Sonny's first actual eventDCB04C3E points to5A736888;
that second event has a null PostRaceActivity. The exporter checks each scalar's
original big-endian bytes against the pinned USA gameplay file, keeping277 race
definition records and29 nonnull next activities.

The actual owner is the original Lua
`stategraph_basicrace_done_handler_stateenter`. Its first three calls are
`Game.DoSpecialFinalization(definition)`, `RaceStatus:DisableBarriers()` and
`RaceStatus:EnableBinBarriers()`. If context.Abandoned is true, it calls
SetRoaming and returns without writing RunningPostRace. Otherwise it first
clears context.RunningPostRace; only when **context.CareerRace** is true and
**definition.PostRaceActivity** is nonnull does it set RunningPostRace and
call Activity.Run with the exact source activity. Without a running chained
activity it calls SetRoaming. CareerRace is a context member; putting it into
the definition silently changes original behavior.

`mw_career_series_done` exports those four ordered commands and the exact
RunningPostRace value/write policy. It does not execute them or acknowledge
unavailable activity/world owners. In particular, forming this plan is not
proof of successful world admission or source finalization. The caller must
persist its pending chain as part of actual career/session ownership so failed
next-world admission cannot silently discard the completed race or award it
again. Source unknown activities remain unavailable; no guessed boss-array
indices or unique-win counter substitutes are used.

Original `Game_DoSpecialFinalization`801C6DF8 is52bytes. With a nonnull activity
it calls `GRaceDatabase::GetRaceFromActivity`801A42B8 then discards that lookup
result. That in turn retrieves its collection key through80056B88 and calls
GetRaceFromCollection801A4364, a linear lookup over existing race parameters.
These inspected functions do not pay cash, mutate parts or create a hidden
reward. Native finalization still needs the actual bound event/context; its
separate source result-prize owner must already have committed its genuine race
result.

The exporter decodes the original compressed Lua payload, verifies its stored
SHA/prototype and directly compares2216 native transitions with execution of
its original instructions:277 source records times all8 combinations of
CareerRace/Abandoned/previous RunningPostRace. Commands, arguments, order and
context write behavior have zero mismatches. Recomputed-CRC malformed packet
counts, record widths, reserved fields and duplicate/zero event keys are also
rejected.

Private packet:
`/workspace/port-research/career-series/native-v1/career-series.nch`,2344bytes,
SHA256`94e2053dff9edc2fb5a4719d349cee659b23c7f20a09536c11f54877e37ab31a`.
No original packet/script payload is committed to Git.

## Persistent runtime owner

NPS now owns a pending source RaceDone transaction. It saves the original
finished event, exact next activity, source run nonce and CareerRace/Abandoned/
previous RunningPostRace context before reversible world operations. The NCH
CRC binds that queue to the same original gameplay/attributes/executable as NCP.
`mw_career_profile_pending_transition` revalidates the source plan after reload;
forged target/context/run values cannot bypass the original rule with a newly
computed save CRC. A queued Activity.Run cannot be cleared by generic cancel or
by bin advancement.

Main supplies CareerRace only for its actual Alias-bound admitted career runs.
This matches original `stategraph_basicrace_initial_handler_stateenter`, which
sets **context.CareerRace = Game.IsCareerMode()**, not a field on the definition.
Explicit quitting supplies Abandoned; an unfinished quit does not create a win.
Actual post-race Retry remains a restart and does not consume a chained Done.

The runtime resolves the current original race for the lookup-only special
finalization, then restores the source current-bin world snapshot. That one
snapshot disables old race-only barrier groups and enables the bin's real
barriers before dispatching the exact next activity. Its next run nonce and
pending clear are one immutable NPS trial, published only after world/actors/
source-player and the native playable session have actually admitted the new
race and the complete save succeeds. Failure cancels the reversible native
session while leaving the old queued event/run/result/prize durable.

SET_ROAMING acknowledges the queue only after actual source-bin restoration.
An unavailable original next type, route, actor or physical provider leaves the
source target pending with Retry Activity / Main Menu choices. Returning to the
main menu preserves that target; Resume admits the same target rather than
starting the next item from a guessed boss array. Existing active runs reload
with their original unconsumed nonce, and committed results reload with their
saved actual placing. Old NPS results that lack a placing remain preserved with
an explicit recovery boundary rather than being silently reset or given a win.

Header words84..108 now contain NCH CRC, source event, next activity,64-bit run,
source context flags and finished placing. Remaining112..127 stay reserved zero;
NPS1 length/version remain22528/version1. Historical zero-chain files remain
readable unchanged. Tests run first Sonny event → source queue → failed next
admission/save → reload → exact second event → final original rewards, checking
that no failed or duplicate notification pays again. They also cover Abandoned
cleanup, wrong-target rejection and immutable failed-trial persistence. Host and
ASan/UBSan checks pass; root owns the combined SDK/emulator verification.
