# Sustained steering and handbrake routing

11 December 2026. `tools/verify_handbrake_sequences.py` extends the existing
bounded original-instruction comparison with sustained control sequences.
It uses the actual stock `tires.STEERING` attribute for the opening BMW,
normal BMW, Cobalt SS, Golf GTI, Lexus IS300 and Fiat Punto.

Each profile runs 240 frames from each of two initial clock values (0 and
100), with positive advancing float clocks. Across 2,880 frames, native
steering output and both rolling histories match the original code exactly.
The wheel-routing prefix also matches for all 2,880 frames, including its
history, changed wheel fields and peak-positive-slip output.

Inputs deliberately cross the handbrake 0.2/0.5 gates, low-speed brake
threshold, signed 80 MPH hard-turn gate, steering directions, and FWD/AWD/RWD
torque splits. Time steps cycle through 1/120, 1/60 and 1/30 second. Optional
tuning presence changes, and handbrake press/hold/release phases exercise the
history floor and recovery. All speed/slip/controller/yaw-limit inputs remain
explicit synthetic fixtures. Wheel coefficient inputs are reset for each
comparison call; this is not an uninterrupted tire-force/vehicle simulation.

Observed witnesses:

| Behavior | Count |
| --- | ---: |
| Rear-wheel handbrake commands | 2,880 |
| Front-wheel handbrake commands | 0 |
| Source hard-turn handbrake multiplier above 1 | 432 |
| History at the original 0.5 floor | 1,368 |
| Released history recovered to 1 | 384 |

The hard-turn multiplier is deliberately preserved. Do not clamp the internal
wheel handbrake coefficient to 1: the original routing can produce 1.5. This
is separate from normalization of the hardware steering axis.

## 3DS control adapter correction

The existing adapter added the Circle Pad axis and D-pad direction before
passing the result into the source gamepad steering path. Combining matching
directions could produce an input near 2 rather than 1; calibrated pad readings
slightly beyond the nominal extent could also exceed the expected range.
`rockport_main.c` now clamps that combined axis to [-1, 1]. Existing dead zone,
direction mapping and in-range values are retained. The change is in the 3DS
input adapter, not the recovered steering curves, yaw assists or handbrake
coefficients.

## Reproduce

```sh
python tools/verify_handbrake_sequences.py --dol /path/to/Speed.dol \
  --attributes /path/to/ATTRIBUTES.BIN --report /tmp/handbrake.json
```

The runner needs the existing Unicorn dependency. The evidence report records
the exact original input hashes and the native arithmetic source hashes. No
game assets or original executable instructions are included in source Git.

The compared windows are steering `802484F8..80248A34` (and its documented
helpers) and wheel-routing prefix `80249910..80249D80`. This does not claim
complete `TuneWheelParams`, tire forces, collisions, camera behavior, or full
drift trajectories. No new drift force or arbitrary handling multiplier was
introduced to make these tests pass.
