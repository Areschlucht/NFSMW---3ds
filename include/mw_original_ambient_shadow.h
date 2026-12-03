#ifndef MW_ORIGINAL_AMBIENT_SHADOW_H
#define MW_ORIGINAL_AMBIENT_SHADOW_H
#include "mw_original_sun.h"
#include "mw_wheel_world.h"
/* Source CarRenderInfo state: its persistent WWorldPos/cached height and the
 * render manager's retained altitude/plane. Initialize from actual construction
 * state; do not infer a ground hit from a rendered mesh. */
typedef struct {
    MwWheelWorldPosition world;
    float cached_height,altitude,plane_source[3];
} MwOriginalAmbientShadowState;
typedef struct {
    float position_source[3],bounds_min[3],bounds_max[3];
    /* Actual DrawAmbientShadow r6 and r7 respectively. The second transform
     * includes translation; do not silently substitute an inverse rotation. */
    float model_source[16],light_matrix_source[16];
    const MwOriginalSunProfile *sun; /* NULL: original no-SunInfo fallback */
    uint32_t game_flow,source_car_type;
    float type4_scale;
    bool collider_present,texture_present;
} MwOriginalAmbientShadowInput;
/* Execute original FindClosestFace(collider,p,use_cache) and HeightAtPoint.
 * State is the caller-owned trial WWorldPos. Validity is its high flags bit;
 * a normal miss returns height0. False means unavailable/malformed query and
 * rolls back the complete shadow production. Native coordinates=(-srcY,srcZ,srcX).
 * The callback must not publish external mutable owner state. */
typedef bool (*MwOriginalShadowGround)(void *,MwWheelWorldPosition *,const float native_point[3],bool use_cache,float *height);
typedef struct {
    float positions_source[16][3],uv[16][2];
    uint32_t rgba,row_rejected[4],strip_mask,queries;
} MwOriginalAmbientShadowGeometry;
/* Original CARSHADOW4x4 grid and three8-vertex triangle strips, not the
 * separate SHADOWRAMP collision-hull projection. Each admitted strip s uses
 * indices [4*s,4*s+4,4*s+1,4*s+5,...,4*s+3,4*s+7]. No GPU/allocation/I/O.
 * Both state and geometry publish only after complete successful production. */
bool mw_original_ambient_shadow_produce(MwOriginalAmbientShadowState *,
    const MwOriginalAmbientShadowInput *,MwOriginalShadowGround,void *,MwOriginalAmbientShadowGeometry *);
/* Source-ordered committed WCollider triangle view, borrowed until its owning
 * physics advance/refresh/respawn/close. This is the actual collider leaf,
 * not a fresh global WGrid query or WWorldPos.Update approximation. */
typedef struct { const MwWheelWorldTriangle *triangles;size_t count; } MwOriginalShadowTerrain;
bool mw_original_ambient_shadow_collider_ground(void *,MwWheelWorldPosition *,const float native_point[3],bool use_cache,float *height);
#endif
