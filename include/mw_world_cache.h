#ifndef MW_WORLD_CACHE_H
#define MW_WORLD_CACHE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "world_collision_runtime.h"
/* Borrowed ORIGINAL big-endian CI64/CARP bytes. The CI asset pointer is not
 * relocated: use asset/asset_bytes explicitly. runtime_flags includes original
 * load-time CI0xC0 mutations; source bytes remain unchanged. */
typedef struct {
    const unsigned char *instance,*asset;
    size_t asset_bytes;
    uint32_t source_ci_offset,source_asset_offset,source_order;
    uint16_t section_id,collision_id,asset_index,runtime_flags,group_id,instance_index;
} MwWorldCacheEntry;
typedef struct {
    const MwWorldCacheEntry *entries;
    size_t count;
    /* True only when original source cache traversal/admission was verified;
       an arbitrary source-package enumeration does not establish this. */
    bool original_order;
} MwWorldCacheList;
/* Enumerate admitted NWC instances in current section/CI traversal order.
 * Snapshots actual group activation, bounded/no allocation/no I/O. Pointers
 * are invalidated by world activation/arena compaction. This alone does not
 * claim original WCollider topology/cache traversal order. */
int mw_world_cache_instances(const WorldCollisionRuntime *,MwWorldCacheEntry *,size_t,size_t *);
/* Original immutable WGrid CGcn/CGrd from L2RA0x3B800 CARP (alignment padding
   excluded). Caller owns raw data and one uint32 offset per cell. Dynamic
   linked-list inserts are deliberately not represented by this static view. */
typedef struct {
    const unsigned char *data;
    size_t bytes;
    uint32_t *node_offsets,rows,columns;
    float origin_x,origin_z,inverse_cell_size;
} MwWorldGrid;
int mw_world_grid_open(const void *,size_t,uint32_t *,size_t,MwWorldGrid *);
/* Source802F5C9C/802F5CF8 traversal then802F1DB0 admission. Static level CIs
   only. Loaded package identity and original instance index resolve node IDs.
   No flat fallback; original_order is true only on successful completion.
   Output list storage must not alias candidates. */
int mw_world_grid_instances(const MwWorldGrid *,const MwWorldCacheEntry *,size_t,
    const float center[3],float radius,uint32_t exclusion_mask,
    MwWorldCacheEntry *,size_t,MwWorldCacheList *);
/* Persistent source-ID lookup built during activation. Sorting only indexes:
   candidates retain source order, and duplicate IDs resolve to their FIRST
   original candidate exactly as the legacy linear resolver. Borrow immutable
   candidates/storage until the next activation; no per-query allocation. */
typedef struct {uint32_t source_id,candidate_index;} MwWorldCacheLookupSlot;
typedef struct {
    const MwWorldCacheEntry *candidates;
    size_t candidate_count;
    const MwWorldCacheLookupSlot *slots;
    size_t slot_count;
} MwWorldCacheLookup;
int mw_world_cache_lookup_build(const MwWorldCacheEntry *,size_t,
    MwWorldCacheLookupSlot *,size_t,MwWorldCacheLookup *);
int mw_world_grid_instances_indexed(const MwWorldGrid *,const MwWorldCacheLookup *,
    const float center[3],float radius,uint32_t exclusion_mask,
    MwWorldCacheEntry *,size_t,MwWorldCacheList *);
typedef struct {WorldCollisionBarrier barrier;float distance_squared;} MwWorldCacheBarrier;
/* Original GetBarrierList802F423C admission and stable ascending distance.
   Requires source ordered CI cache. Currently admits the exact identity basis
   represented by validated NWC; other bases are explicit unsupported inputs.
   Caller capacity failure preserves output, and reports required count. */
int mw_world_cache_barriers(const MwWorldCacheList *,const float center[3],
    float radius,uint32_t exclusion_mask,MwWorldCacheBarrier *,size_t,size_t *);
typedef struct {
    float requested_position[3],requested_radius;
    float last_requested_position[3],last_requested_radius;
    float region_position[3],region_radius,last_refreshed_position[3];
    bool initialized;
} MwWorldCacheRegion;
/* Source WCollider Refresh/GetUpdateMask/InRegion/CalcNewRegion. Pure staged
   producer: returned mask requests real CI/barrier/triangle/OBB rebuilds.
   Commit next only after all requested lists have actually been produced.
   type_mask is the actual constructor mask, never inferred from readiness.
   Level activation invalidates the owning cache before this call. */
int mw_world_cache_region(const MwWorldCacheRegion *,const float position[3],
    float radius,bool keep_valid,uint32_t type_mask,MwWorldCacheRegion *next);
#endif
