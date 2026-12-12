#ifndef MW_ORIGINAL_AI_NAVIGATION_H
#define MW_ORIGINAL_AI_NAVIGATION_H
#include "mw_original_race_ai.h"
#include "mw_original_road_nav.h"
/* Actual AIVehicle::UpdateRoads owner operation. The supplied navigation is a
   trial copy; do not mutate a committed owner through context. Other owner/task
   effects must join the caller's enclosing transaction. No nearest-node or
   synthetic waypoint policy is supplied by this adapter. */
typedef bool (*MwOriginalAIUpdateRoads)(void *,const MwOriginalRoadNetwork *,MwOriginalRoadNav *);
/* World-aware owner update shares the staged source RNG with seek advancement. */
typedef bool (*MwOriginalAIUpdateRoadsWorld)(void *,const MwOriginalRoadNetwork *,MwOriginalRoadNav *,MwOriginalRoadRouteWorld *);
/* GetSeekAheadPosition with the recovered native WRoadNav constructor, clone,
   filters and Direction advance. The current segment flags are read from the
   actual updated navigation, not input.current_segment_flags. On success,
   current navigation, source RNG and seek cache publish together. Failure
   leaves these objects and refreshed unchanged. Cached calls still update
   roads. Actual owner construction/strategy/current-road acquisition remain
   mandatory and are not activated in main by this helper. */
bool mw_original_ai_navigation_seek(const MwOriginalRoadNetwork *,
    MwOriginalRoadNav *current,MwOriginalRoadRouteWorld *,MwOriginalRaceAISeekState *,
    const MwOriginalRaceAISeekInput *,MwOriginalAIUpdateRoads,void *,bool *refreshed);
bool mw_original_ai_navigation_seek_world(const MwOriginalRoadNetwork *,
    MwOriginalRoadNav *current,MwOriginalRoadRouteWorld *,MwOriginalRaceAISeekState *,
    const MwOriginalRaceAISeekInput *,MwOriginalAIUpdateRoadsWorld,void *,bool *refreshed);
/* Reusable caller-owned storage, allocated before simulation. Storage must be
   aligned as reported, must not alias state/input/output, and is not reentrant.
   No initialization is needed. The work entry avoids a large stack trial. */
size_t mw_original_ai_navigation_workspace_bytes(void);
size_t mw_original_ai_navigation_workspace_alignment(void);
bool mw_original_ai_navigation_seek_world_work(const MwOriginalRoadNetwork *,
    MwOriginalRoadNav *current,MwOriginalRoadRouteWorld *,MwOriginalRaceAISeekState *,
    const MwOriginalRaceAISeekInput *,MwOriginalAIUpdateRoadsWorld,void *,bool *refreshed,
    void *workspace,size_t bytes);
#endif
