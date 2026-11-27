# Original source player in the current application

`mw_driving_app` owns source NVR/NDP/MMP/BND/NBS/NVP loading, original terrain
placement, the numerical driving session, and its real static-world transaction.
The normal player path in `rockport_main.c` uses this adapter, preserving the
existing streaming/career/render application. Its inputs are source gas, brake,
handbrake, steering and NOS. Position/yaw are outputs of the full source body;
the former planar controller does not update this player.

All63 stock physical profiles are admitted through the staged
`physics/vehicle-bindings.ndb`. NDB1 has a16-byte `<4sIII>` header: magic,
version1, count, record stride104. Records are `<II48s48s>`: unique ascending
physical key, collision model key, zero-padded NUL-terminated ASCII physical
profile basename and BND basename. Catalog length/order/keys/names/padding are
validated before lookup. Physical identity is authoritative; model identity
alone cannot distinguish the opening BMW preset from other BMW profiles.
Installed performance recipes still require corresponding actual source
component sidecars; the adapter does not turn a rival preset into a stock car.

The BND ROOT `extra` signed shorts become the original model offset. The source
body matrix passes through the original render conversion, then the existing
mesh normalization is reversed before rendering. No prototype art-ground
correction is added. Wheel display uses numerical wheel angular speeds.

## Original scheduling and collision events

`SimSystem::UpdateFrame80276A94` increments `Sim::Internal.mTime` before
`RunAllTasks80276C50`. A spawn takes the current Sim time; the first source task
sees current time plus1/60. It does not invent a nonzero initial clock to avoid
ring-average behavior.

`Scheduler::RunNormalSpeed801ED928` runs normal task priorities0..7, then calls
`EventManager::RunEvents801EB69C` at801EDA08 each tick. ECollision construction
801D5D24 stores the queued info; its virtual destructor801D5D94 calls
`Sim::Collision::Respond80277FF8` while the queue drains. Consequently the
source suspension collision listener runs after Physics and affects the next
Physics task's wall steering, rather than the task that produced the event.

The adapter stages actual collision records after the numerical chassis tail,
using the actual cached signed speed, physical dimensions, body getters and
captured task time. It commits the source player listener only after the full
physics transaction succeeds. Failed ticks publish nothing. Optional external
consumers receive the original ordered records after this commit; damage,
audio and other game listeners remain their separate consumers.

This order is valid for one admitted source player against the supported
static world. Multiple physical actors require all OnBegin/integration tasks,
then moving pairs, then all OnEnd tasks, then vehicle Physics behaviors, then
the shared event drain. Adding a pair inside one player's OnEnd would give the
wrong scheduler order. Visual NPCs are not claimed to be dynamic physics.

## Validation

`tools/verify_driving_app.py` loads the exact staged installation ROOT, including
its binary physical bindings, original event catalog, activation, grid, full
surfaces and selected car sidecars. Its1500-tick terrain trajectory exercises
source acceleration, braking, steering, handbrake, walls and post-Physics
collision-listener effects. It checks read-only model conversion, genuine
terrain queries, original independent body reset, and failed respawn preserving
the admitted actor. The same executable runs under ASan/UBSan.

The initial BMW pass completed1500ticks with178wall contacts and112queued
collision records. This validates the native integration and memory ownership;
it is not a complete original-game trajectory comparison or a hardware FPS
claim. The earlier world-only harness intentionally omitted owner event
listeners and therefore has different resulting contacts.

NIS consumers can share the loaded per-profile asset context: model-offset and
global-ground getters do not require a driving session. `clone_reset` creates
an independently owned numeric body/init using original terrain placement,
without moving the player. The source NIS suspension task remains distinct
from the normal human driving task.

## Actual sabotage command and EngineBlown bridge

`mw_driving_app_story_command` stages/validates an actual source Sabotage call
at the last committed Sim time, then atomically updates backend story state
and the EngineRacer modulation deadline. Repeated Sabotage while active is the
source no-op and does not postpone the deadline. The normal numerical engine
executes the original RPM ripple and Blow branch; it emits its real one-shot
EngineBlown output at the deadline. The app records that committed event serial
and exposes gear/wake/engine effects at the post-Physics publication boundary.

Main mirrors the actual engine state/time and consumes that EngineBlown serial
for career progression. Its streamed path no longer runs an independent
frame-clock engine timer or removes raw throttle after the script blows: the
original engine itself suppresses applied throttle. A60-tick continuation test
issues Sabotage, verifies duplicate/no-op and rejected invalid commands, and
checks exactly one event and zero actual engine throttle despite held gas.
