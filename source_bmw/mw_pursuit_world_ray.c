#include "mw_pursuit_world_ray.h"

bool mw_pursuit_world_ray_bind(MwPursuitWorldRayContext *out,const MwWorldGrid *grid,
    const MwWorldCacheLookup *lookup,MwWorldCacheEntry *scratch,size_t capacity,uint32_t mask){
    if(!out||!grid||!lookup||!scratch||!capacity||
       (const void *)scratch==(const void *)lookup->candidates)return false;
    *out=(MwPursuitWorldRayContext){.grid=grid,.lookup=lookup,.scratch=scratch,
        .capacity=capacity,.exclusion_mask=mask,.ready=true};
    return true;
}
void mw_pursuit_world_ray_invalidate(MwPursuitWorldRayContext *context){
    if(context)*context=(MwPursuitWorldRayContext){0};
}
bool mw_pursuit_world_ray_query(void *opaque,const float from[4],const float to[4],
    unsigned mode,bool *actual_hit){
    const MwPursuitWorldRayContext *context=opaque;
    if(!context||!context->ready||!actual_hit||mode!=3)return false;
    MwWorldRayHit hit;
    int result=mw_world_raycast_grid(context->grid,context->lookup,from,to,
        context->exclusion_mask,mode,context->scratch,context->capacity,&hit);
    if(result<0)return false;
    *actual_hit=result>0;
    return true;
}
