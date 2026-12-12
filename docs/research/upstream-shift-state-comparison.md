# Recovered gear and clutch transitions

11 December 2026. Upstream remains pinned to
`dbalatoni13/nfsmw@80993f35224c61d2f1b135beba76c6f8234c7940`.

The next comparison extends the scalar torque audit to repeated state changes.
It compiles upstream `EngineRacer::OnGearChange`, its actual ratio/delay getters,
the actual `Clutch` class, `UMath::Ramp`, and the engagement-policy block from
`EngineRacer::OnTaskSimulate`. Attribute accessors supply synthetic values.
Clutch fields are exposed for observation; their arithmetic bodies are unchanged.
The normal source task order is retained: timer/coupling update occurs before
the later engagement decision. No automatic-shift or full-engine substitute
is used as a reference.

Each of 256 sequences runs 512 frames. Inputs include current-gear requests,
reverse, neutral, forward gears, the declared `G_MAX` rejection sentinel,
all three clutch modes, zero and short engagement durations, time steps around
the countdown boundary, and throttle/angular-speed values immediately around
the idle engagement thresholds. Negative enum values are excluded from the
C++ reference to avoid depending on undefined enum conversion behavior.
Native invalid-input guards remain covered separately by existing tests.

## The host conversion discrepancy

The unadapted upstream helper divides RPM by `9.5492958f`. With the recorded
host compiler and `-ffp-contract=off`, the first disagreement appears in reverse
at engine speed `335.103271484375`, shaft speed zero, throttle immediately below
0.1, and idle RPM 800. The host reference remains disengaged while the native
implementation starts engaging. The differing threshold then propagates to
later state observations; the reported 11,547 differences are not 11,547
independent bugs.

The original GameCube code uses multiplication by the float literal at
`803FBB0C`, `0.10471976548433304`. The existing native implementation retains
that behavior. A targeted replay of the first discrepancy through the original
USA DOL instruction windows agrees with the native result. Another 2,592 cases
around the threshold, plus a second explicit witness, also agree bit for bit:
2,594 original-instruction comparisons, zero differences.

This establishes a platform arithmetic requirement, not a claim that the
upstream project's original compiler necessarily generates the wrong code.
A different compiler or its floating-point options can lower the same C++
differently. Do not patch every upstream division globally or replace the
verified native threshold just to match default host code generation.

The comparator's explicit `--gamecube-conversion` adapter changes only that
conversion helper to the original literal multiplication. The resulting
131,072 gear requests and 131,072 clutch steps produce zero differences across
1,179,648 observed results/state fields. ASan and UBSan pass for this harness.
No driving runtime arithmetic change was necessary.

Evidence:

- `upstream-shift-state-host.json`: unadapted host conversion and its first mismatch.
- `upstream-shift-state-gamecube.json`: explicitly adapted helper, zero mismatches.
- `original-clutch-boundary.json`: independent original-instruction boundary check.

Reproduce the adapted comparison:

```sh
python tools/compare_upstream_shift_state.py --upstream /path/to/nfsmw \
  --gamecube-conversion --sanitize --report /tmp/shifts.json
```

Without `--gamecube-conversion`, the documented host comparison returns a
nonzero status and records the differences. This intentional failure must not
be presented as a passing raw-upstream comparison.

Reproduce the original-instruction check with the existing Unicorn dependency:

```sh
python tools/verify_clutch_conversion_boundary.py --dol /path/to/Speed.dol \
  --report /tmp/original-clutch.json
```

## Remaining scope

These are authorized gear commits and selected clutch transitions. Automatic
shift policy, wheel torque application, collisions, input/camera fidelity and
complete original vehicle trajectories remain separate checks. Inputs at the
original instruction windows are supplied explicitly by the existing bounded
Gekko runner; this does not execute the full original scheduler or game.

## Profile-load diagnostics

`mw_driving_app_open` now reports the particular car body/owner packet rejected
by validation, a physical key mismatch, or failure of owner-context creation.
Binding-catalog failures mention `vehicle-bindings.ndb` and the requested car
key. This replaces the ambiguous combined "Source profile identity mismatch"
message without relaxing validation or changing the serialized formats.

The memory-profile runtime fixture corrupts the body and owner packets
individually, verifies distinct errors and no published application object,
restores the bytes, and then runs its full 1,560-tick driving fixture. These are
synthetic failures, not identification of the user's console fault. The exact
console error is still needed before claiming that save/map loading is fixed.
