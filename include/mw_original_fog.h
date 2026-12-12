#ifndef MW_ORIGINAL_FOG_H
#define MW_ORIGINAL_FOG_H
#include <stdbool.h>
#include <stdint.h>
/* Original RegionQuery inputs in source units. A loader/spatial query must
 * supply these; authored debug override values are not gameplay defaults. */
typedef struct {
    float falloff,falloff_x,falloff_y,distance_start,distance_power;
    uint32_t distance_color;
} MwOriginalFogRegion;
/* Exact eFogParams layout. RGB is source byte order after eSetupFog; the last
 * color byte is retained from the previous state, as in the original writer. */
typedef struct {
    float start,end,intensity,falloff_y;
    unsigned char color[4];
} MwOriginalFogParams;
typedef struct {
    uint32_t type; /* GX_FOG_NONE=0 or GX_FOG_PERSP_LIN=2 */
    float start,end,near_z,far_z;
    unsigned char color[4];
} MwOriginalFogGx;
/* Original eSetupFog8010873C..80108880 arithmetic after CalculateRegionInfo.
 * If source strength <=1e-5, only intensity is cleared; other values persist.
 * Failure leaves output unchanged. Previous and output may alias. */
bool mw_original_fog_setup(const MwOriginalFogRegion *,const MwOriginalFogParams *previous,
    MwOriginalFogParams *output);
/* Original eSetFogEnable argument construction, independent of its command
 * cache. These are GX depth parameters, NOT guessed eye-distance fog settings.
 * Inactive source gameplay requires no new fog pass. */
bool mw_original_fog_gx(const MwOriginalFogParams *,bool enabled,MwOriginalFogGx *);
#endif
