#ifndef MW_FENG_IMAGE_H
#define MW_FENG_IMAGE_H
#include <stdbool.h>
#include <stdint.h>
#include "mw_feng_transform.h"

/* Original DefaultTextureInfo is the supplied DEFAULTALPHA texture. Handle0
 * resolves to this texture when the original caller requests fallback. */
#define MW_FENG_DEFAULT_TEXTURE_KEY UINT32_C(0x66994f4a)
/* Original FEngSetTextureHash changes only Handle and these dirty flags.
 * Caller stores new_handle separately. Same-handle assignment preserves flags;
 * no UV, authored Size, script key, or resource request index is changed. */
uint32_t mw_feng_image_texture_flags(uint32_t old_flags,uint32_t old_handle,uint32_t new_handle);
/* Original FEngGet/SetBottomRightUV convert between normalized lower-right UV
 * and source texture pixels. Source dimensions1..32767. Setter always adds
 * FF_DirtyCode, even if the resulting UV equals its previous value. These
 * allocation-free helpers reject nonfinite/invalid inputs transactionally.
 * Upper-left UV, authored Size and script keys are not modified. */
bool mw_feng_image_get_bottom_right(const float normalized[2],uint32_t width,uint32_t height,float pixels[2]);
bool mw_feng_image_set_bottom_right(float u_pixels,float v_pixels,uint32_t width,uint32_t height,
    uint32_t old_flags,float normalized[2],uint32_t *new_flags);
/* Live pose only, for the image/group center convention used by the icon
 * scroller. Center is raw Pos.x/y; Pivot/parents do not enter these getters.
 * TopLeftY preserves the source GetTopLeftX -> SetTopLeft round trip, including
 * its possible X last-bit change. Rejection preserves output/state. These do
 * not implement FEObject::SetPosition's all-script-base-key/cache updates. */
bool mw_feng_image_get_center(const MwFengObjectData *,float center[2]);
bool mw_feng_image_set_center(MwFengObjectData *,float x,float y);
bool mw_feng_image_set_top_left_y(MwFengObjectData *,float y);
#endif
