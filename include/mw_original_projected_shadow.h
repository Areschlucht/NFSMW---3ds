#ifndef MW_ORIGINAL_PROJECTED_SHADOW_H
#define MW_ORIGINAL_PROJECTED_SHADOW_H
#include "mw_original_ambient_shadow.h"
#define MW_PROJECTED_SHADOW_MAX_VERTICES 204
#define MW_PROJECTED_SHADOW_MAX_STRIPS 28
typedef struct {
    float points[16][4],dimensions[3],clamp_sin,clamp_cos;
    uint16_t atan_table[257];
} MwOriginalProjectedShadowProfile;
typedef struct {float position_source[3],uv[2];} MwOriginalProjectedShadowVertex;
typedef struct {uint16_t first,count;} MwOriginalProjectedShadowStrip;
typedef struct {
    MwOriginalProjectedShadowVertex vertices[MW_PROJECTED_SHADOW_MAX_VERTICES];
    MwOriginalProjectedShadowStrip strips[MW_PROJECTED_SHADOW_MAX_STRIPS];
    uint32_t rgba,vertex_count,strip_count,hull_count,queries;
} MwOriginalProjectedShadowGeometry;
typedef struct {
    const MwOriginalProjectedShadowProfile *profile;
    const MwOriginalSunProfile *sun;
    float position_source[3],model_source[16];
    float elevation_scale;
    uint32_t game_flow,source_car_type,usage;
    int32_t lod,source_part_lod;
    bool enabled,texture_present;
} MwOriginalProjectedShadowInput;
/* Private DOL-derived profile (point cloud, source atan table, exact constant
 * bSinCos(4000) values). No allocation. Whole validation before publication. */
bool mw_original_projected_shadow_profile_open(MwOriginalProjectedShadowProfile *,const void *,size_t);
/* Complete observable caller/entry gates. Render owner admission remains the
 * caller's responsibility; normal source draw-argument0 is this API's context. */
bool mw_original_projected_shadow_eligible(const MwOriginalProjectedShadowInput *);
/* Uses the same trial WWorldPos/plane as the preceding actual ambient call.
 * Output strips are contiguous triangle strips; common packed producer colour
 * still requires original eAddColour/psModulate conversion at the renderer.
 * Coordinates are original source worldXYZ. No per-frame allocation or I/O.
 * State/output publish only after complete successful production. */
bool mw_original_projected_shadow_produce(MwOriginalAmbientShadowState *,
    const MwOriginalProjectedShadowInput *,MwOriginalShadowGround,void *,MwOriginalProjectedShadowGeometry *);
#endif
