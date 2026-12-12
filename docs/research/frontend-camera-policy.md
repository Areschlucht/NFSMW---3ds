# Original menu camera caller policy

The upstream `GarageMainScreen::HandleTick` is marked `UNSOLVED`. Its current
C++ reconstruction incorrectly puts `SetDesiredOrientation` after the branch
that handles changed screens and idle rotation. Following that C++ literally
would reset the transition on every tick. The shipped USA GameCube binary
contains an additional gate.

The original function starts at `803a4fcc`. Its relevant control flow is:

1. `803a51c8..803a5210`: compare the attributed current screen key with the
   previously selected screen key. On a change, set the idle timer to truncated
   `camera.cam_anim_speed * 60`, clear both idle flags, then enter the desired
   orientation block at `803a5250`.
2. `803a5214..803a524c`: for an unchanged screen, enter that same block only
   when `bTimeToRotate` is true. Set the same timer and set the first-pass flag.
3. `803a5250..803a52cc`: store the current screen key and that screen's
   `cam_user_rotate`. If `CameraPushRequested` is false, call
   `SetDesiredOrientation` at `803a52c8` with the original orbit, look-at, bank,
   FOV, duration, damping and period fields. Otherwise skip that call.
4. An unchanged screen without the idle condition branches from `803a5218`
   directly to `803a52d0`, bypassing the whole desired-orientation block. It
   calls `HaveAttributesChanged`; if that returns true it would snap the current
   orientation. The shipped `HaveAttributesChanged` at `803a4880` is exactly
   `li r3,0; blr`, so that branch never snaps in this release.

Consequently, a stable original screen normally allows a transition to finish
without resetting it. The comparison is the original **screen collection key**,
not the camera collection key: different screens may reference the same camera.
`FindScreenInfo` uses the controlling package's basename and original career,
customization, car-lot, quick-race, options, online or career-manager context.
Prototype page enum changes are not a complete replacement for that lookup.

## Garage entry and package lifecycle

`UpdateCurrentCameraView` at `803a54ac` returns unless a camera push is pending
or its force argument is true. It sets the current orientation from
`angle_entry_<garage>`, then the desired orientation from
`angle_final_<garage>`, using the final record's own transition fields. It clears
`CameraPushRequested` before returning.

`BackgroundLoaded` at `803a56e4` rebuilds the backdrop models, forces this
entry-to-final transition and calls the camera's `Update(0)`. This is the original
background-load trigger, rather than a guessed movement between static poses.

`HandleShowPackage` at `803a5f90` makes the car visible. Except in Quick Race
(the mode bit tested at `803a5fbc`), it forces the same camera transition,
calls `Update(0)`, then sets `CameraPushRequested` true. That ordering matters:
the pending push suppresses the ordinary screen-key transition until the
corresponding original lifecycle clears or consumes it. The constructor starts
with the screen key zero and push false and invokes `HandleTick(0)` after
creating the camera. This document does not establish a full package-message
order for every menu path.

## Original idle and manual orbit

The idle timer is a tick counter, not a seconds timer. `803a5060..803a50b0`
decrements it only when all three manual orbit/zoom inputs equal zero, it is
positive, and the camera-debug flag is disabled. Rotation becomes eligible
when the timer is zero, the current screen allows user rotation, and automatic
movement is not already active. On the first eligible pass the screen pose is
reselected and its animation duration is allowed to elapse. On the next eligible
pass the existing camera mover receives horizontal rotation speed `0.5`; the
auto-active flag becomes true. This rotates the camera, not the car model.
Manual orbit events restore the original 300-tick return timer.

The original supplied `GLOBAL-FE_ATTRIB.BIN` (SHA-256
`adbb364d58f348ee95d2b59e99d0312b1bd8079d77be7bc76bd40461ee2cc9c2`)
and its supplied base-attribute dependency report `cam_user_rotate=false` for
all eleven currently recovered screen references:
`mainmenu`, `career_master`, `quickrace_master`, `challengeseries`,
`option_master`, `mc_master`, `mycarsmanager`, `career_manager`,
`career_car_select`, `carlot_car_select`, `carlot_showcase`.
Do not add an idle orbit to those screens merely because the mover supports it.
Other customization packages require their own original records and policy.

The recovered authored references also distinguish `career_manager` to
`angle_career_manager`, and `career_car_select` to `angle4_d`, while car-lot
selection uses `angle_carlot_car_select`. A generic car browser mapping is not
proof that all those modes have the correct original viewpoint.

## Evidence and current integration boundaries

`tools/frontend_camera_policy_reference.py` runs two bounded, unpatched
`HandleTick` fragments with explicit synthetic entry state and stops before
external calls. Verification on 12 December 2026 passed 256 idle-decision cases
and eight changed-screen/idle/push combinations with zero mismatches. It also
checks the constant-false implementation bytes of `HaveAttributesChanged`.
The private report is
`/workspace/port-research/menu-reference/frontend-camera-policy-verification.json`.
This verifies the caller branches and counter decisions, not the full frontend
package stack, attribute lookup, user-input dispatch or hardware presentation.
Passing `--attributes` and `--frontend-attributes` also checks the source hashes
and exports the eleven screen-to-camera references and each original
`cam_user_rotate` field, including its attribute provenance.

The current native `update_frontend_camera` correctly avoids unconditional
per-frame desire calls and starts an entry-to-final move on platform admission.
It still uses prototype page/screen identities for subsequent transitions,
omits original package/push and idle-input state, and uses a limited explicit
camera-name map. Existing manual car rotation in `GARAGE` is not original
camera orbit. These are integration boundaries, not reasons to substitute new
art or invent transition tuning.
