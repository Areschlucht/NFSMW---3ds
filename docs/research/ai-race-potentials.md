# Original AI race potentials

`mw_ai_race_compute_potentials` ports the complete numeric body of GameCube
`AIActionRace::ComputePotentials` at `800184A0` (3256 bytes). Its external
interfaces remain explicit inputs. This does not recover the original road
navigator or make the current native opponent controller original racing AI.

The original list is **VEHICLE_PLAYERS**, not the opponent roster. In career
mode, successful player Performance getters produce componentwise maxima;
the source opponent's runtime `B1ECE070` skill then produces the acceleration,
handling and top-speed biases. No successful getter retains the previous
bias. Outside that career branch the source clears the bias.

Physical grip, NOS boost/capacity and AI top-speed limits use minima across the
owner and actual players, followed by the original bias interpolation. The
source aerodynamic downforce helper is linear in its supplied speed. AI top
speed is raw physical m/s, not the normalized frontend speed rating.

`tools/build_ai_race_potentials.py` runs the original
`Physics::Info::ComputeAccelerationTable` constructor path for all 44 actual
physical profiles, using original attributes and stock performance providers.
The private NAP2 pack contains those stock physical fields, ten acceleration
samples per profile, and 66 actual source opponent skill rows. NAP1 remains
readable. Custom preset upgrades and later tuning require actual runtime
providers; stock data must not be represented as an upgraded preset.

Validation uses `tools/ai_race_potentials_reference.py`: 4,624 complete,
unmodified original ComputePotentials calls (4,096 boundary cases plus 528
actual stock-profile combinations), 3,927,643 emulated PowerPC instructions,
and zero float-bit mismatches. Native sanitizer tests cover the numeric
contract, retained bias, stock readers, and malformed packet rejection. Source
executable, original attributes, generated cache and reference captures stay
outside Git.

The current application loads the source-bound provider pack. Its native
route planning and speed policy remain explicitly separate; connecting an
original numeric helper does not establish original route/lane/occlusion or
look-ahead behavior.
