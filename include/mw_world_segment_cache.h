#ifndef MW_WORLD_SEGMENT_CACHE_H
#define MW_WORLD_SEGMENT_CACHE_H
#include "mw_world_cache.h"
/* Source802F5FF8 then802F241C, immutable static WGrid lists with live admitted
 * CI candidates. type_mask is source manager mode (0..3); static list zero is
 * source-independent of that mode. No dynamic linked-list registry implied.
 * Two-pass publication preserves output on capacity/error; budget reports the
 * required count with original_order=false. Output must not alias candidates.
 */
int mw_world_grid_segment_instances_indexed(const MwWorldGrid *,const MwWorldCacheLookup *,
    const float from[4],const float to[4],uint32_t exclusion_mask,uint32_t source_type_mask,
    MwWorldCacheEntry *,size_t,MwWorldCacheList *);
#endif
