#ifndef MW_ORIGINAL_SUN_H
#define MW_ORIGINAL_SUN_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Authored original SunInfo records. Positions remain source render XYZ,
 * not viewer/native physics axes. Borrow the validated packet for its lifetime. */
typedef struct { const unsigned char *data;size_t bytes;uint32_t count; } MwOriginalSun;
typedef struct {
    uint32_t key;
    const char *name;
    float position[3],shadow_position[3];
} MwOriginalSunProfile;
bool mw_original_sun_open(MwOriginalSun *,const void *,size_t);
bool mw_original_sun_get(const MwOriginalSun *,uint32_t index,MwOriginalSunProfile *);
bool mw_original_sun_find(const MwOriginalSun *,uint32_t key,MwOriginalSunProfile *);
/* Original DrawAmbientShadow802D002C..0074 + bNormalize80060AC0:
 * normalize(shadow light position - car source position), including the
 * original zero-length fallback (1,0,0). Not a shadow geometry/projector. */
bool mw_original_sun_shadow_direction(const MwOriginalSunProfile *,const float car_source[3],float direction_source[3]);
#endif
