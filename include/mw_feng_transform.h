#ifndef MW_FENG_TRANSFORM_H
#define MW_FENG_TRANSFORM_H
#include <stdbool.h>
#include <stdint.h>
/* FEObjData's original field order. This is native state, never a cast of a
 * borrowed file pointer. Colors are signed BGRA words, not packed RGBA. */
typedef struct {
    int32_t color_bgra[4];
    float pivot[3],position[3],rotation_xyzw[4],size[3];
} MwFengObjectData;
/* Original source matrix order (translation in elements12..14). Parent may
 * be NULL; otherwise parent_color_bgra must supply the original byte channels.
 * Does not add the screen center, apply clipping or choose visibility/order.
 * Failure leaves both outputs untouched. */
bool mw_feng_transform(const MwFengObjectData *,float extra_scale,
    const float parent[16],const uint8_t parent_color_bgra[4],
    float output[16],int32_t output_color_bgra[4]);
#endif
