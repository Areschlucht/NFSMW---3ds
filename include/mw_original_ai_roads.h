#ifndef MW_ORIGINAL_AI_ROADS_H
#define MW_ORIGINAL_AI_ROADS_H
#include "mw_original_ai_navigation.h"
typedef struct {int16_t segment;uint32_t direction;float parameter,lane_offset;} MwOriginalAIPathSpot;
typedef struct {
    MwOriginalRoadNav current,future;
    MwOriginalRoadCookies current_cookies,future_cookies;
    float last_full_update,last_update,far_position[3],far_direction[3];
    int16_t previous_segment,previous_node;
} MwOriginalAIRoadsState;
typedef struct {
    float source_clock,position[3],world_velocity[3],forward[3];
    bool perpetrator_is_racing,source_racer_filter_enabled;
} MwOriginalAIRoadsInput;
/* Actual road_walker::walk_road owner boundary. bool reports successful
   execution; found is the original search result. All three original path_spot
   records must be produced in source order. A nearest-segment approximation,
   generated road point or successful empty callback is not this operation. */
typedef bool (*MwOriginalAIRoadWalker)(void *,const float position[3],const float direction[3],
    float near_distance,float far_distance,int16_t previous_segment,int16_t previous_node,
    bool racing,MwOriginalAIPathSpot spots[3],bool *found);
/* Complete path_spot::init_nav80020438 at its source admitted segment boundary.
   Uses actual original profiles/geometry and preserves destination owner state.
   All tracked outputs are unchanged on rejection. */
bool mw_original_ai_path_spot_init(const MwOriginalRoadNetwork *,const MwOriginalAIPathSpot *,
    MwOriginalRoadNav *,MwOriginalRoadCookies *);
/* Second init_nav80020604 projects the actual target onto source lane bounds
   through InitLaneOffset before snapping. It does not choose a nearest road. */
bool mw_original_ai_path_spot_target(const MwOriginalRoadNetwork *,const MwOriginalAIPathSpot *,
    const float target[3],MwOriginalRoadNav *,MwOriginalRoadCookies *);
size_t mw_original_ai_path_workspace_bytes(void);
size_t mw_original_ai_path_workspace_alignment(void);
bool mw_original_ai_path_spot_init_work(const MwOriginalRoadNetwork *,const MwOriginalAIPathSpot *,
    MwOriginalRoadNav *,MwOriginalRoadCookies *,void *workspace,size_t bytes);
bool mw_original_ai_path_spot_target_work(const MwOriginalRoadNetwork *,const MwOriginalAIPathSpot *,
    const float target[3],MwOriginalRoadNav *,MwOriginalRoadCookies *,void *workspace,size_t bytes);
/* Complete UpdateRoads80021A28 owner scheduling/corrections/full-result install.
   Required source walker acquisition remains explicit. Failed execution rolls
   back state and RNG; found=false is a successful source outcome and retains
   its original timer/filter changes. Existing source owners seed these fields;
   no owner constructor, task scheduling or main AI activation is invented. */
bool mw_original_ai_roads_update(const MwOriginalRoadNetwork *,MwOriginalAIRoadsState *,
    MwOriginalRoadRouteWorld *,const MwOriginalAIRoadsInput *,MwOriginalAIRoadWalker,void *);
/* Compose actual dual-road update and seek in one transaction. Common clock,
   body velocity and race/filter values come from roads_input. seek_input adds
   the real pursuit state. No owner/nav/RNG changes publish if seek later fails. */
bool mw_original_ai_roads_seek(const MwOriginalRoadNetwork *,MwOriginalAIRoadsState *,
    MwOriginalRoadRouteWorld *,MwOriginalRaceAISeekState *,const MwOriginalAIRoadsInput *,
    const MwOriginalRaceAISeekInput *,MwOriginalAIRoadWalker,void *,bool *refreshed);
/* Work entries borrow aligned, non-aliasing, non-reentrant caller storage.
   Allocate once before simulation; no initialization or runtime allocation.
   Separate actors/threads need separate workspaces. All capacity/alignment
   rejections preserve committed state, RNG and output. */
size_t mw_original_ai_roads_workspace_bytes(void);
size_t mw_original_ai_roads_workspace_alignment(void);
size_t mw_original_ai_roads_seek_workspace_bytes(void);
size_t mw_original_ai_roads_seek_workspace_alignment(void);
bool mw_original_ai_roads_update_work(const MwOriginalRoadNetwork *,MwOriginalAIRoadsState *,
    MwOriginalRoadRouteWorld *,const MwOriginalAIRoadsInput *,MwOriginalAIRoadWalker,void *,
    void *workspace,size_t bytes);
bool mw_original_ai_roads_seek_work(const MwOriginalRoadNetwork *,MwOriginalAIRoadsState *,
    MwOriginalRoadRouteWorld *,MwOriginalRaceAISeekState *,const MwOriginalAIRoadsInput *,
    const MwOriginalRaceAISeekInput *,MwOriginalAIRoadWalker,void *,bool *refreshed,
    void *workspace,size_t bytes);
#endif
