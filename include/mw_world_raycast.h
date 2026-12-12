#ifndef MW_WORLD_RAYCAST_H
#define MW_WORLD_RAYCAST_H
#include "mw_wheel_world.h"
#include "mw_world_segment_cache.h"
typedef struct {float from[4],to[4],source_length;} MwWorldRayQuery;
typedef struct {
 float point[4],normal[4];uint32_t surface_key;
 uint32_t source_ci_offset,source_asset_offset;
 uint16_t kind,section_id,wall_index;
} MwWorldRayHit;
/* Exact CheckHitWorld endpoint copy/length/minimum .01 extension.
   Returns1 prepared,0 genuine zero-length ray,negative malformed. */
int mw_world_raycast_prepare(const float from[4],const float to[4],MwWorldRayQuery *);
/* Original MakeSegSpaceMatrix80307E0C. Exposed for unchanged-source proof. */
int mw_world_raycast_segment_matrix(const float from[3],const float to[3],float matrix[16]);
/* Original general segment FindFaceInCInst/FindFaceInTriStrip for actual static
   identity CIs. Matrix is original segment-space frame from the helper above.
   No visual mesh, flattening or missing-bank success fallback. */
int mw_world_raycast_instance_face(const MwWorldCacheEntry *,const float matrix[16],
 const float end[3],uint32_t exclusion_mask,MwWheelWorldTriangle *,float *gap);
/* Native static-identity query on its ACTUAL ordered segment CI
   admission list. mode1 triangles,mode2 barriers,mode3 both. The source wall
   hit shortens the triangle segment, preserving original precedence. Returns
   1hit,0genuine miss,negative malformed/unsupported/budget. Query must be the
   single prepare result used to construct this exact admission list. */
int mw_world_raycast_list(const MwWorldCacheList *,const MwWorldRayQuery *,
 uint32_t exclusion_mask,unsigned mode,MwWorldRayHit *);
/* No allocation, I/O or arbitrary CI enumeration. Caller owns scratch until
   activation changes. Failure preserves hit output; a zero-length ray misses.
   Full mixed-mode original CheckHitWorld comparison remains pending. */
int mw_world_raycast_grid(const MwWorldGrid *,const MwWorldCacheLookup *,
 const float from[4],const float to[4],uint32_t exclusion_mask,unsigned mode,
 MwWorldCacheEntry *scratch,size_t capacity,MwWorldRayHit *);
#endif
