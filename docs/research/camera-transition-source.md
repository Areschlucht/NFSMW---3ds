# Original chase constructor transition helpers

`mw_camera_transition` recovers the numerical EyeCubicInit, LookCubicInit,
FovCubicInit and final constructor continuity/snap gate. These helpers are **not
activated in chase_camera.c or rockport_main.c**. Actual previous-camera
selection, original CameraAI velocity ownership and the constructor call site
must be supplied before activation; no prior frame difference is substituted
for the original eye/look velocity producers.

## Previous-camera initializers

Original CameraMover reads its attached CameraAI record through offset1C.
EyeCubicInit80067DC8 reads eye position+40 and velocity+1E8;
LookCubicInit80067EEC reads look position+60 and velocity+208. Both:

1. Extrapolate position by the original float1/30 second with fused adds.
2. Optionally transform that point using the supplied world-to-space matrix.
3. Set each cubic's current value, setting state2 only when it differs from
   that channel's existing target. Targets and curve coefficients are retained.
4. Subtract the optional anchor velocity from original world eye/look velocity.
5. Multiply all three derivative axes by **the first channel's duration**.
6. Optionally transform the derivative with W0, then set current derivatives,
   setting state2 when they differ from existing target derivatives.

The optional matrix and anchor velocity correspond to original constructor
arguments. They are not inferred from arbitrary renderer frames. Null inputs
retain the original helper's optional-argument behavior. Point/direction
transforms preserve the original paired-single operation ordering.

FovCubicInit80067D1C reads original uint16 FOV turns at CameraAI+C4 and uint16
FOV velocity at+26C. It performs the same1/30 extrapolation and duration-scaled
derivative initialization, with the original state2 comparisons.

## Constructor continuity gate

The bounded source window800725E4..80072878 computes current and desired view
directions from eye/look channel values and targets. After source normalization,
it allows continuity only when all of these are true:

- The actual prior-camera constructor argument exists.
- Current-to-desired eye distance is at most50 source world units.
- The normalized current/desired viewing-direction dot product is at least
  original float-0.9.

Allowed continuity writes ignoreSnapSeconds1. Otherwise it snaps eye, look,
up and FOV values/derivatives to their respective target/target-derivative and
sets their cubic states0. Forward channels are not snapped by this gate.
The helper leaves unrelated camera fields unchanged. The caller still owns
the constructor's preceding ordinary impact/bookkeeping clears and later
activation. Invalid native input/output rejects transactionally.

## Verification

`tools/verify_camera_transition.py` executes the uploaded original functions
and bounded constructor gate unchanged, using the existing checksum-pinned
Dolphin reciprocal-square-root estimate reference for the source math model.
There are no executable bytes or source asset payloads in the native module.

The latest run passes:

- 2,048 Eye/Look initializer executions, comparing6,144 whole44-byte cubic
  states, including optional matrix/anchor combinations and zero durations.
- 1,024 FOV initializers, comparing all44 channel bytes.
- 1,024 constructor gates, comparing all affected whole channel bytes and
  ignoreSnapSeconds. Includes50-unit boundaries, random translated views,
  facing boundaries near-0.9, zero-length/parallel/opposed views and no prior
  camera.

Zero mismatches. Private report:
`/workspace/port-research/camera-fidelity/transition-channels.json`.
This remains a bounded offline PPC semantic model, not a physical-console
trace or proof of the missing previous-camera providers.

`tests/test_camera_transition.py` separately passes strict host compilation,
ASan/UBSan, duration scaling, W0 translation exclusion, target preservation,
snap/continuity behavior and transactional malformed-input rejection.
