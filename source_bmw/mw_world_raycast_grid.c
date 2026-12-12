#include "mw_world_raycast.h"
int mw_world_raycast_grid(const MwWorldGrid *grid,const MwWorldCacheLookup *lookup,
 const float from[4],const float to[4],uint32_t mask,unsigned mode,
 MwWorldCacheEntry *scratch,size_t capacity,MwWorldRayHit *out){
 if(!grid||!lookup||!out||(!scratch&&capacity)||mode<1||mode>3)return -1;
 MwWorldRayQuery query;int rc=mw_world_raycast_prepare(from,to,&query);if(rc<=0)return rc;
 MwWorldCacheList list;
 rc=mw_world_grid_segment_instances_indexed(grid,lookup,query.from,query.to,mask,mode,scratch,capacity,&list);
 if(rc<0)return rc;
 return mw_world_raycast_list(&list,&query,mask,mode,out);
}
