# Original seek with native road navigation

`mw_original_ai_navigation_seek` connects the recovered
`AIVehicle::GetSeekAheadPosition800221AC` scheduler to the existing native
original-road constructor, clone and Direction navigation implementation.
It supplies real source road positions rather than a native waypoint follower
or a successful callback returning an invented seek point.

The caller supplies the actual `UpdateRoads80021A28` owner operation. The adapter
passes a trial copy of current navigation to that operation on **every** call,
including a cached seek. It then reads the actual updated segment's flags from
the unchanged road network. The stale caller `current_segment_flags` value is
not used. Other owner/task effects in the callback must participate in the
caller's enclosing world transaction; the callback cannot mutate a committed
owner through its context.

The source ordering matters. The original creates a temporary ownerless
`WRoadNav`, then calls `InitFromOtherNav803012FC` at80022270. Only afterward does
it set the race filter, lane type3 and cop filter at80022298/2A0/30C, followed by
path type0 and navigation type2. Applying the filters before clone would rebuild
its initial geometry with the wrong lane policy. The adapter preserves this
order, including the constructor's width1 and default lane/filter state during
clone. The temporary navigation uses real native `IncNavPosition802FDC90`,
source route selection and RNG, lane profiles and original spline arithmetic.

Seek cache, updated current navigation and route-world RNG publish together
after a successful call. A rejected road update, invalid updated segment or
later clone/advance failure leaves all three and the caller's `refreshed`
output unchanged. Temporary navigation is bounded automatic storage and owns
no heap allocation. The actual current navigation is never advanced to the
seek point; only the temporary source clone is advanced.

## Verification

`vehicle_ai_navigation_reference.py` runs the entire unchanged original seek
function **and** actual original road constructor/reset, selective clone,
route selection, spline evaluation and advancement in the same reference
execution, using unchanged Rockport road arrays. Actual `UpdateRoads` acquisition,
interface getters and spline memory allocation/free remain explicit boundaries.
No seek/clone/advance numeric result is supplied by the reference callbacks.

The December2 run passed512calls with zero seek-cache float-bit or RNG
differences:74cached calls,23invalid navigation results,415refreshes and3755
actual segment transitions. The owner update changed the current segment on
all512calls; every update published, including cached calls. Another512injected
bad-current-segment rejections preserved current navigation, cache, RNG and
the `refreshed` output. Private report:
`/workspace/port-research/race-ai/ai-navigation-integration-dec02.json`.

`test_original_ai_navigation.py` runs an ASan/UBSan fixture for the actual native
constructor/clone/advance on a small explicit straight-road fixture. It checks
cached owner updates, refresh positions, unchanged current navigation parameter,
invalid-nav cache behavior, update rejection, late clone rejection, invalid
updated segment and nonfinite input rejection without owner side effects.

## Remaining live gameplay work

This adapter is not installed on main opponents. The actual owner construction,
current-road acquisition and `UpdateRoads`, action/task/strategy scheduling,
desired speed, avoidance/occlusion and enclosing multi-vehicle simulation remain
required. The callback is a required original operation, not permission to insert
a nearest-segment approximation. Main race/police activation and a complete
GameCube trajectory comparison are not established by this increment.
