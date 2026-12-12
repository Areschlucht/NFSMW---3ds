# Handbrake motion and committed wheel rotation

12 December 2026. This is native integration evidence on the existing original
Rockport assets. It is not a comparison with complete original-game vehicle
trajectories and does not establish 1:1 drift handling.

`verify_handbrake_motion.py` runs the opening BMW and all four starter cars in
both steering directions. Three replays per case use the same event spawn:

1. Single-tick driving without the handbrake.
2. The same driving with a one-second handbrake intervention.
3. The second replay with four physics ticks per application advance call.

The first 240 ticks are identical. Cars approach at full throttle, enter the
handbrake phase at about 14–24 m/s, then release with countersteering. The final
brake-hold phase can engage the original automatic reverse behavior; its
ending absolute speed must not be interpreted as a stopping-distance metric.

The handbrake changes actual rear-wheel speeds, yaw and lateral motion in all
ten car/direction cases. Rear-wheel speeds resume after release while at least
two wheels are grounded and the car is still moving. Pull-phase differences
exclude frames after either replay has contacted a wall. Most cases eventually
reach a wall during recovery; only the unobstructed observations are evidence
for release behavior. No synthetic road, fake drift force or disabled collision
system is used to get a desirable result.

## Wheel animation correction

Previously, `rockport_main.c` integrated visual wheel rotation once per rendered
update using the last angular speed multiplied by the number of completed
physics ticks. When several ticks fit in one rendered frame, that treats every
tick as if it had the final speed. Rapid acceleration and handbrake locking
therefore produced frame-grouping-dependent wheel animation.

`MwDrivingApp` now accumulates visual wheel phase in its per-tick commit hook
using each committed wheel's actual angular speed. The view publishes those
four angles and the renderer consumes them directly. A successful respawn
resets them; a rejected respawn retains them. No phase is published for an
aborted tick. The angles never feed forces, contact, steering, engine state or
collision behavior.

The fixture checks the single-tick sum explicitly and compares the four-tick
replay with the same single-tick replay at every shared boundary. All 135 shared
boundaries per case match both motion and wheel phase. The old approximation
differs at 120 boundaries per case, proving the test actually exercises the
error rather than passing with stationary/all-zero wheels. Reset and rejected
respawn checks exercise phase lifetime as well.

All five cars, both directions, and all three replays pass ASan/UBSan. There are
16,200 committed simulation ticks in this suite. The streamed ARM SDK build
also compiles and links. Evidence is in `handbrake-motion.json`; full CSV traces
remain in private `port-research/driving-session/handbrake-verified-20261212`.

```sh
python tools/verify_handbrake_motion.py \
  --root /path/to/private/staged/nfsmw-rockport \
  --activation /path/to/private/career-bin15.nws \
  --profiles m3gtre46careerstart cobaltss gti is300 punto \
  --sanitize --output /tmp/handbrake-motion
```

This correctness fix belongs to the original-game baseline phase described in
`PROJECT-DIRECTION.md`. It is not the deferred general optimization pass or a
new dual-screen feature.
