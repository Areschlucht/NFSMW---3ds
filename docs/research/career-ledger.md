# Source-backed mutable career ledger

`mw_career_ledger` adds persistent native career state after the actual opening
car purchase. It consumes the source-bound NCP packet; no thresholds, race lists,
prizes, bounty, milestones, opponent defeats or reward-card outcomes are invented.
It is a native ownership/save adapter around recovered source consumers, not the
whole original career interpreter or an original GameCube save implementation.

## Race wins and cash use different lifetimes

Original `GRaceBin::RefreshProgress`801A9B60 iterates exactly the current bin's
WorldRaces and calls `GRaceDatabase::CheckRaceScoreFlags(key,2)`801A4B8C. It adds
one for each source event whose persistent score has bit2. Repeating that event
cannot add another distinct world-race victory. Source setters store the count
at GRaceBin+1A and completed challenge count at+18, both unsigned16 fields.

The source challenge recount includes ordinary GMilestone entries whose state
byte+8 equals4 AND speedtrap entries for which the actual HasState(4) getter
succeeds. This module accepts a snapshot from those real producers; it never
turns elapsed time, police contact, race completion or proximity into milestones.
The supplied source completed count must fit the original unsigned16 field.
Player bounty is a separate authoritative aggregate, not cash or event prizes.

The wallet award in `Game.NotifyRaceFinished`801C3A48..3B28 requires rank1, a
local controller profile, career mode2 and a clear current-race cash latch.
Its event's source CashValue is added once per race instance, with unsigned32
addition. An earlier globally won event is not disqualified by that local cash
window. `begin_race` provides a monotonic native run ID and new latch; repeated
finish notification for one ID rejects atomically, but a later legitimate run
of the same event may pay again. Losing results never award a prize or win flag.
The NCP exporter verified that represented CashValue values are nonnegative exact
integers, so the source float-to-integer truncation does not change these values.
Optional bonuses, engine-loss compensation and reward-card cash are not granted
by this ordinary race result path.

## Rival conditions and repeated boss notifications

`summary` counts actual won keys in each bin's source WorldRaces and compares the
real challenges and player bounty against all three source thresholds. It does
not automatically consume the source check_rival transition: `rival_unlocked`
acknowledges actual rival state entry/SMS handling and then permits source boss
events. Initial ordinary availability remains the original InitiallyUnlocked
trigger targets. A completed bin's source done handler unlocks its WorldRaces;
previously entered bins retain their availability after tier advancement.

The actual `stategraph_race_bin_rival_unlocked_handler_notifyraceplacement`
increments NumRivalRacesWon whenever a qualifying placement message's Activity
matches a source BossRaces element. That script does NOT maintain a set of
uniquely defeated boss event keys. The ledger preserves this distinction, while
preventing one native race-result transaction from being delivered twice.
Its transition to done occurs when the counter equals the source boss count.
It does not claim that the surrounding original game normally schedules repeated
identical boss events; this is the script's demonstrated numeric behavior.

## Next tier and required reward/media flow

The original rival accept notification hash406415E3 at80126F24 requires
bMidRivalFlow=false and frontend flags bit0x20000. It emits
`EEnterBin(CurrentBin-1)` at80126FDC..FE4 and starts uiRepSheetRivalFlow stage1.
The actual EEnterBin constructor801D7C38 writes the profile CurrentBin through
a decreasing loop, enables new bin milestones/speedtraps, applies baseline
unlocks when outside gameplay, and requests scenery refresh. Those real external
consumers must be admitted by the app before committing its ledger copy.
`accept_rival_done` changes the native bin only after completed rival state and
an explicit accept; it cannot be used as a free tier selector.

The source uiRepSheetRivalFlow::StartFlow80129F38 and Next80129F60 then use:

1. SafeHouseMarkers.fng: real reward-card selection/award acknowledgment.
2. SafeHouseRegionUnlock.fng only when the NEW bin is8 or12.
3. MC_Main_GC.fng only when actual MemoryCard::ShouldDoAutoSave(false) requests
   it. This is an autosave screen, NOT a movie.
4. SafeHouseRivalBio.fng for the next rival.
5. Movie stem `blacklist_%02d`, formatted with the new current bin.
6. On new bin13 only, `storyfmv_rap30` if source CareerSettings.SpecialFlags bit10
   was clear. The original sets that bit before starting the movie.
7. Actual control/free-roam handoff after the flow.

The API exposes these as explicit phases and original asset identifiers.
`flow_finished` only acknowledges an actually completed consumer, or its source
accepted skip; it cannot select marker cards, award pink slips, fabricate a
successful autosave, or mark a missing video played. `source_special_flags` is
an explicit initialization input, preserving existing source one-time state.
Final bin1's epic pursuit, reward/ending and game-beaten state remain story-owned;
this adapter refuses a generic bin1->0 progression instead of inventing an ending.

## Ownership and persistence

The ledger owns sorted source event win keys, per-bin challenge and boss counters,
entered/done/unlocked masks, real wallet/bounty snapshots, flow state and run IDs.
It has no file I/O or borrowed mutable pointers. Mutations validate first and
result application uses a trial copy. The caller should similarly copy the
ledger, apply a result/flow transition, persist successfully, then publish that
copy. Activation/media/reward failures must retain the last committed state.

`save/load` encode a fixed2048-byte NCL1 sidecar with Alias ID, NCP packet CRC,
version, lengths, reserved-zero fields and CRC32. The format is separate from
existing NCS opening-career files; it neither overwrites nor silently migrates
old saves. The app owns atomic .pending/.bak file handling. Load rejects unknown
or future-bin win keys, impossible entered/done masks, out-of-order run IDs,
missing boss state, impossible flow/bin combinations and malformed reserved
storage, even when the CRC is recomputed. Alias or source-packet mismatches
reject without modifying the existing ledger.

## Validation and limits

`tools/career_ledger_reference.py` runs1024 unchanged original PPC
RefreshProgress calls across all16 source bins with randomized score flags,
ordinary milestone states and speedtrap states. Native ledger world-win counts
match. It also runs24 unchanged original boss Lua sequences (including repeated
same-Activity sequences), and42 original rival-accept UI calls covering career
flag and mid-flow gates. There are zero mismatches. Source code windows and
SHA256 identities are retained in the private report:
`/workspace/port-research/career-progression/ledger-reference.json`.

`tests/test_career_ledger.c` checks loss/win/repeat prizes, unique world wins,
duplicate result rollback, exact rival threshold gates, actual source boss
counter behavior, bin15->14 flow admission, region and once-only rap-sheet
branches, preserved old-event availability, Alias-bound round trips and all2048
single-byte save corruptions. Strict warning builds and ASan/UBSan pass.

These checks establish bounded consumers and native state ownership. They do
not establish full original pursuit/milestone production, reward/pink-slip UI,
complete original profile persistence, whole-car physics, or a complete career
playthrough. Missing producers must remain unavailable rather than granting
progress through invented substitutes.
