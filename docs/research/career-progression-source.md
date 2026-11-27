# Original career race availability and rival conditions

`mw_career_progression` reads the source-bound NCP1 packet exported by
`tools/career_progression_source.py`. It does not replace the original career
stategraph, save progress, count victories, award cash, produce pursuit bounty,
or complete milestones. These producers and the actual unlock lifecycle remain
separate requirements. Unsupported race rules must still be excluded by the app.

The exporter uses the matching USA GAMEPLAY, ATTRIBUTES and DOL and original
bin fields. Every scalar and typed-key reference is checked against its original
big-endian bytes. Source SHA256 identities are embedded and checked by the C
reader; the packet has bounded sections, ordered contiguous lists and CRC32.
No original assets or generated packet are committed to Git.

The exact field/consumer bindings used here are:

- `BinIndex`6ce23062, `WorldRaces`a7ef40ef, `BossRaces`d5a174aa.
- `RequiredRacesWon`d617fedc, `RequiredChallenges`6dd4b98b,
  `RequiredBounty`d3657d92.
- `engage.RaceTriggers`58dc14c0, `InitiallyUnlocked`ea855eaf,
  `TargetActivity`277566f3, and `CashValue`d8baa07b.

The original `stategraph_race_bin_unlock_races_handler_stateenter` clears its
local counters, obtains WorldRaces/BossRaces counts, then enumerates the actual
RaceTriggers array in order. Only a true InitiallyUnlocked field causes
`Game.UnlockRace(TargetActivity)`. It then changes state to `introduce_rival`.
The C initial list is that exact ordered list of targets, rather than all folder
children, all source race definitions, or an inferred list of nearby markers.

For bin15 immediately after purchasing the first car, the initial targets are:

| Source event | Key | Source CashValue |
| --- | --- | ---: |
| 15_1_1_circuit | 8005864a | 1500 |
| 15_3_1_knockout | fb37e4ed | 1500 |
| 15_2_1_sprint | 96b4a884 | 1500 |

The 15_1_2_circuit engage marker targets dcb04c3e but InitiallyUnlocked is false.
The two BossRaces are dcb04c3e and 5a736888, in original order. CashValue is only
the data field; this reader does not assume it can always award that amount.

The original `stategraph_race_bin_check_rival_handler_stateenter` obtains fresh
`Bin.GetNumRacesWon(BinIndex)`, `Bin.GetNumChallengesPassed(BinIndex)` and
`Game.GetPlayerBounty()`. It selects `rival_unlocked` only when all three counters
are at least their corresponding source threshold; otherwise `rival_locked`.
Bin15 requires3 wins,3 milestones and20,000 total bounty. The helper evaluates
those comparisons only. Repeated-event counting, legitimate challenge/bounty
production and SMS/rival-introduction state are not guessed.

Validation executes the unchanged original Lua5.0 instructions in a bounded
inspection interpreter with explicit external getters/functions. Unsupported
opcodes fail. The two compressed scripts are re-decoded from the SHA-pinned
original GAMEPLAY and checked against their decoded hashes and prototypes.
The check covers417 rival threshold boundary combinations across all16 bins and
16 complete initial-unlock enumerations, including original numeric FORLOOP.
All matched with zero mismatches. This is source script/data evidence, not proof
of complete career gameplay or native physics fidelity.

Private generated packet:
`/workspace/port-research/career-progression/native-v1/career-progression.ncp`
(3296 bytes); adjacent JSON retains all source fields/trigger provenance and the
verification summary. The packet contains16 bins and300 race references across
world/boss/initial lists. Initial bin16 has no such lists; its opening scripted
sequence belongs to `mw_career`, not this progression table.

`tests/test_career_progression.py` compiles the C reader with strict warnings and
checks all bin threshold boundaries, exact bin15 initial ordering/prizes, boss
exclusion, every single-byte packet corruption and CRC-valid structural errors.
Set `NFSMW_CAREER_PROGRESSION` to a private packet path outside this workspace.
Missing private fixtures skip that fixture test; they do not generate game data.

Reproduce the exporter with `PYTHONPATH=tools:/workspace/toolchains/python-deps`,
passing `--catalog`, `--gameplay`, `--attributes`, `--dol`, `--scripts` (existing
private decoded-scripts.json), and `--output`. Original HUFF script decoding uses
the already installed source inspection dependencies.
