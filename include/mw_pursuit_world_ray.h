#ifndef MW_PURSUIT_WORLD_RAY_H
#define MW_PURSUIT_WORLD_RAY_H
#include "mw_pursuit_owner.h"
#include "mw_world_raycast.h"

/* Borrowed immutable activation snapshot plus caller-owned scratch. The owner
   must invalidate BEFORE replacing/compacting any grid, lookup or CI storage,
   and bind again only after a coherent activation has completed. Scratch must
   not alias lookup candidates and cannot be shared by concurrent queries. */
typedef struct {
    const MwWorldGrid *grid;
    const MwWorldCacheLookup *lookup;
    MwWorldCacheEntry *scratch;
    size_t capacity;
    uint32_t exclusion_mask;
    bool ready;
} MwPursuitWorldRayContext;

/* Transactional binding; invalid arguments leave the previous binding alone.
   This validates ownership inputs, not original mixed-mode query parity. */
bool mw_pursuit_world_ray_bind(MwPursuitWorldRayContext *,const MwWorldGrid *,
    const MwWorldCacheLookup *,MwWorldCacheEntry *,size_t,uint32_t exclusion_mask);
void mw_pursuit_world_ray_invalidate(MwPursuitWorldRayContext *);
/* MwPursuitWorldRay-compatible callback. Mode3 is the only supported source
   perception mode. False leaves actual_hit untouched, so the existing sight
   consumer rolls back its staged state instead of manufacturing visibility.
   Current geometry service is restricted to static identity instances. */
bool mw_pursuit_world_ray_query(void *,const float from[4],const float to[4],
    unsigned mode,bool *actual_hit);
#endif
