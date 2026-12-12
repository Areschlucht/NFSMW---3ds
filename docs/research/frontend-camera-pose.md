# Original frontend camera pose

`mw_frontend_camera_pose` implements the numerical pose inputs used by the
USA GameCube `SelectCarCameraMover::CreateCameraMatrix` at `800787ac`. The
input record is the original vertical angle, horizontal angle, radius, bank,
FOV and look-at XYZ. Outputs remain in original source XYZ; the renderer must
apply its usual `(X,Z,-Y)` basis to eye, target and up together.

This function introduces no new art, camera tuning, placement offsets or
authored motion. It converts the original spherical inputs through the
recovered operations:

- Degrees become unsigned 16-bit turns by multiplying by 65536, truncating to
  a signed integer, dividing by 360 toward zero, then retaining the low bits.
- Original `eSin` at `8010b0fc` supplies the orbit sine/cosine. This is a
  different polynomial and reduction from the engine's `bSin`; substituting
  the latter changes the authored static poses.
- The inverse rotation/translation gives the original eye. The look-at XYZ
  is independent; it is not added as an orbit-center offset to the eye.
- `CameraMover::ComputeBankedUpVector` at `80066708` normalizes the actual
  look-at minus eye with the original two-step reciprocal-square-root stage.
  Its axis-rotation bank uses `bSin`/`bCos`, preserving their separate math.
- Matrix zero terms produce positive zero in published eye/up channels,
  including the tested axis-aligned cases.

The native function validates finite inputs, supported signed conversion
bounds and positive radius before publication. Rejected calls preserve all
three output arrays. Existing `mw_original_camera_placement.c` and
`mw_gekko_math.c` provide the recovered `bSin` and square-root routines; libm
provides explicit fused multiply-add, not replacement trigonometry.

`tools/verify_frontend_camera_pose.py` builds the native implementation and
executes the SHA-pinned, unpatched original construction in the bounded
Gekko reference. It stops at `eCreateLookAtMatrix`'s entry at `8010af38` and
reads the actual eye, target and up pointers. The original matrix, bank and
normalization producers run unchanged. The external checksum-pinned Dolphin
estimate model is used only by the offline reference, never by the native
game. The verifier emits no executable code or game assets.

Verification on 12 December 2026: all 18 authored camera records, 2048 seeded
random finite poses and 36 axis-aligned poses matched bit for bit across all
nine output floats: **2102 cases, zero mismatches**. An additional 24
non-finite-input cases were rejected without output mutation. The private
result is `/workspace/port-research/menu-reference/frontend-pose-verification.json`.

This verifies numerical eye/target/up construction for these cases. It does
not establish whole menu fidelity, final view/projection matrix parity,
camera transition timing, user-controlled orbit, original selection policy,
rendering fidelity or hardware performance. The offline paired-single model
does not establish exception-flag behavior or every exact fused rounding tie.
