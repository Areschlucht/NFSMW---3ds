#ifndef MW_WORLD_POSITION_GLOBAL_H
#define MW_WORLD_POSITION_GLOBAL_H
#include "mw_wheel_world.h"
/* Caller owns actual active candidate snapshot and scratch. Global queries use
   original radius-zero WGrid admission at their actual raised query point,
   independently of the owning car's collider cache. No allocation/I/O. */
typedef struct {
    const MwWorldGrid *grid;
    const MwWorldCacheEntry *candidates;size_t candidate_count;
    MwWorldCacheEntry *scratch;size_t scratch_capacity;
    uint32_t unknown_surface_key;
    MwWheelWorldPosition placement_position;
    bool placement_started;
    const MwWorldCacheLookup *lookup; /* optional immutable activation index */
} MwWorldPositionGlobal;
/* Source803080AC/803082D4. Returns0 cached face reused,1 lookup executed,
   negative malformed/unsupported/budget. A completed lookup may miss; inspect
   source valid bit0x80000000. use_cache is the actual bool argument, not an
   independent road-material preference. State is transactional on error. */
int mw_world_position_global_find(MwWorldPositionGlobal *,MwWheelWorldPosition *,
    const float point[3],bool use_cache);
/* Original WWorldPos.Update with null collider: actual global list query,
   keep-valid/material/counter behavior and source contact plane. Return1valid,
   0 normalmiss,negative failure. State/plane transactional on failure. */
int mw_world_position_global_update(MwWorldPositionGlobal *,MwWheelWorldPosition *,
    float plane[4],const float point[3],bool use_cache,bool keep_valid);
/* Actual fresh-WWorldPos(.025 offset) GetWorldHeightAtPoint and, if requested,
   original rigorous vertical-segment fallback. Return1hit,0genuinemiss,negative
   malformed/unsupported/budget. Height/normal unchanged on normalmiss/error. */
int mw_world_position_global_height(MwWorldPositionGlobal *,const float point[3],
    bool rigorous,float *height,float normal[3]);
/* Original SetVehicleOnGround initializes ONE WWorldPos with physical body
   halfheight then reuses it for all four source wheel queries. Call before
   each placement transaction; rigorous center uses a separate fresh query. */
bool mw_world_position_global_placement_begin(MwWorldPositionGlobal *,float halfheight);
/* Source placement uses global FindClosestFace(point,bool) on its shared world
   position. Both meaningful original args flow through unchanged. Compatible
   with MwVehicleGroundPlacementHooks.height; context=MwWorldPositionGlobal*. */
bool mw_world_position_global_placement_height(void *,const float point[3],
    bool rigorous,bool source_find_bool,bool *hit,float *height);
#endif
