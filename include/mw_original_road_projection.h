#ifndef MW_ORIGINAL_ROAD_PROJECTION_H
#define MW_ORIGINAL_ROAD_PROJECTION_H
#include "mw_original_road_nav.h"
/* Exact InitAtSegment80301D8C for non-traffic navigation types0/2/3. Original
   traffic InitLaneOffset has a separate lane pairing policy and is rejected.
   Caller supplies the original candidate segment; no grid/search guess here.
   keep_centre is the source final bool: true skips lateral initialization.
   Every failure preserves navigation and cookie output. */
bool mw_original_road_project_segment(const MwOriginalRoadNetwork *,
    MwOriginalRoadNav *,MwOriginalRoadCookies *,uint16_t segment,
    const float position[3],const float direction[3],bool keep_centre);
/* Actual Reverse802FC1C0. Source global804FFEF4 and IsOnRacePath are explicit
   owner observations, consulted only with the navigation's real race filter.
   Default ownerless walker navigation has that filter false. */
bool mw_original_road_project_reverse(const MwOriginalRoadNetwork *,
    MwOriginalRoadNav *,MwOriginalRoadCookies *,bool actual_filter_global,
    bool actual_is_on_race_path);
bool mw_original_road_project_snap(const MwOriginalRoadNetwork *,
    const MwOriginalRoadNav *,float requested_offset,float *);
#endif
