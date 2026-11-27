# Original race countdown policy

`mw_race_countdown` implements the numeric state and captured command boundaries
of the original USA GameCube `Countdown::BeginCountdown` (`801462EC`),
`Countdown::Update` (`80145F10`) and `GetSecondsBeforeRaceStart` (`8014633C`).
The application can now use this policy through
`mw_playable_race_source_countdown` and `mw_playable_race_source_update` in the
existing race controller. The older explicit-duration interface remains for
native adapter callers and tests; it cannot update an active source countdown.

The source constructor sets value -1 and second timer 0. Begin sets value 4 and
requests input locking. The first admitted frontend Update immediately emits 3;
later Updates emit 2, 1 and GO after one source second each. An Update decrements
at most once, so a stalled frame cannot skip several digits. GO dispatches the
countdown-done message, switches the main and shadow text using original language
key `61223AB5`, releases driver/input locks, and remains displayed for six source
seconds. The source race controller starts only on the actual GO command, with
zero race elapsed time and no sweep through countdown motion.

The supplied time is the original pause-aware 4000Hz tick. Conversion uses the
exact original float `0.0002500000118743628`, signed wraparound tick subtraction,
and separate single-precision rounding. Tick 0 and `INT32_MAX` are source clock
sentinels: the UI hides and resets its second timer without changing its digit.
Missing group/main/shadow references leave the entire source countdown unchanged.
`GetSecondsBeforeRaceStart` is not clamped: a delayed Update can yield negative
seconds even while the last digit remains displayed. Native `countdown_us` is
only a nonnegative HUD hint, never the authority driving source transitions.

Returned commands identify original animation hashes, number/GO text changes,
start sound, countdown-done notification and driver/input lock changes. This
numeric module does not play a sound or claim that original FE animation/render
and message consumers have completed. The application must consume commands
through its admitted frontend/audio/controller implementations. The source clock
itself is an explicit caller boundary; a native pause-aware clock producer is not
the original global time service.

`tools/race_countdown_reference.py` executes unchanged checksum-pinned original
functions, capturing actual external FE, sound, event and controller calls.
4096 complete Update calls, 4096 GetSeconds calls and seven Begin calls match
all scalar state, float bits and modeled commands. External numeric code is not
stubbed; side-effect boundaries are explicit, including both number/shadow writes,
both original GO language hashes, and all four driver-controller commands.
Private evidence: `/workspace/port-research/race-countdown/verification.json`.

The existing playable controller's 82 source courses / 1156 ordered gate/lap/
finish notifications still pass ASan/UBSan. New integration cases cover frontend
unavailability, first digit, exact one-second boundary, delayed digit progression,
pause, source GO, six-second hide, no frozen-motion sweep, wrong update API and
rollback of display/timer when race progress fails. These remain native race
geometry/ranking adapters, not proof of original checkpoint narrowphase, racing
AI, start-grid layout, complete original race scripts or whole-game fidelity.

Reproduce the independent source comparison:

```
PYTHONPATH=tools:/workspace/toolchains/python-deps python tools/race_countdown_reference.py \
  --dol /path/to/private/Speed.dol --output /tmp/countdown.json --cases 4096
```
