# Original dual-road AI owner

`mw_original_ai_roads_update` ports the entire control flow and numeric owner
state updates of `AIVehicle::UpdateRoads80021A28`. It operates on actual current
and future source road navigations, their cookie ownership, the original world
RNG, source clock and real body position/velocity/forward values. It does not
replace current-road acquisition with a nearest-node policy.

The original close-road test is distance below20metres with both navigations
valid. In that case the source20ms minimum update interval is preserved, and
the0.33second full-update interval selects incremental correction versus a new
road search. Race filters are set at the source point after the early throttle
gate. Incremental current-road correction projects displacement into source
forward/lateral axes, snaps lanes, changes offset and advances the actual native
navigation. Future-road correction retains the original speed-relative spacing,
far-position direction, distinct lateral scaling and original route RNG.

A full refresh calls the actual required `road_walker::walk_road` operation.
Its source near/far distances are **max(speed,2)** and **max(2*speed,90)**,
retaining the original separate division and multiplication rounding. At speeds
below1 the actual owner forward vector supplies direction and magnitude. The
three source path spots install current, future and far navigation in order;
the actual previous segment/node and far position/direction update afterward.
An ordinary original `found=false` outcome still retains its source timer and
filter writes. Execution failure rejects the transaction instead.

`MwOriginalAIPathSpot` retains the source16-byte shape: signed segment at0,
direction word at4, parameter at8 and lateral offset at12. Both complete
`path_spot::init_nav` consumers are implemented. The first at80020438 installs
actual segment direction and parameter, source bounds/controls/splines, cookie
reset and lateral offset. The second at80020604 runs the actual navigation-type2
`InitLaneOffset803013E0` projection against the target, rebuilds native source
bounds/controls/splines, resets cookies and snaps the resulting selectable lane.
Its traffic navigation-type1 branch is inapplicable because this wrapper sets
navigation type2 first; no traffic branch is replaced by type2 behavior.

## Shared owner and seek transaction

The world-aware `mw_original_ai_navigation_seek_world` passes the trial source
RNG into the owner update. `mw_original_ai_roads_seek` combines the full dual-road
owner with seek cache and RNG in one publish boundary. The original seek entry
remains available for callbacks that do not own source RNG mutations.

This avoids a subtle incorrect integration: the seek adapter must not snapshot
RNG before owner advancement and then discard the owner's RNG result. Nor may
it commit the full owner and later reject seek, leaving navigation and cache
from different ticks. Shared body/time/race-filter observations in the composed
entry come from the supplied actual road-owner input. Original pursuit state
still comes from its actual seek observation.

The live integration uses caller-owned workspace entries described in
`original-ai-workspaces.md`. These stage the complete owner and navigation
outside the call stack, reuse path scratch and avoid duplicated full owner
copies in the composed entry. Main opponents must use these entries; the
original stack-based convenience wrappers remain available for host callers.
No helper allocates runtime heap storage.

## Verification

`vehicle_ai_roads_reference.py` executes unchanged original UpdateRoads and its
actual original path-spot/native numerical consumers against the original
Rockport arrays. Body/interface values and the road walker's three actual input
records are explicit boundaries; the native result is not used to supply an
original UpdateRoads numeric result.

The512case run passed every represented owner state byte, native geometry
float, RNG result and ordered search argument with zero mismatches. Coverage:
251search calls including35ordinary not-found results,133incremental updates,
128throttled calls,119current-road and65future-road advances. All512complete
original target-aware path-spot initializations also match. Each case tests a
search execution failure retaining the previous owner/RNG state. Report:
`/workspace/port-research/race-ai/ai-roads-owner-dec02.json`.

Another32calls run **GetSeekAheadPosition plus real UpdateRoads together** in
the unchanged original reference, comparing complete native owner, seek cache,
RNG and search dispatch with zero mismatches. Report:
`/workspace/port-research/race-ai/ai-roads-owner-combined-dec02.json`.

Host ASan/UBSan fixtures cover full install, original not-found behavior,
combined owner/seek commit, rollback on search failure, cached world-aware RNG
publication and rollback after a later clone failure. The original navigation
fixture remains passing through the compatibility entry.

## Remaining integration

The actual source road-walker/grid acquisition is a required provider and is
being recovered separately; an empty callback is not valid. Main owner
construction, task/action scheduling, strategy/desired speed, body-interface
production and avoidance/occlusion are separate responsibilities. This module
does not set interface-presence flags, activate live opponents or establish a
complete original-game trajectory match.
