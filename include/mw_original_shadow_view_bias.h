#ifndef MW_ORIGINAL_SHADOW_VIEW_BIAS_H
#define MW_ORIGINAL_SHADOW_VIEW_BIAS_H
#include <stdbool.h>
/* Source car Render computes(distance-.25)/distance for the actual camera
 * eye and CarScaleMatrix translation. Units are original source world units.
 * False rejects unavailable/nonfinite/zero-distance input without publishing.
 * Multiplying camera-space XYZ by this scale expresses the original view-
 * centred homothety; no world-space ground offset is part of this function. */
bool mw_original_shadow_view_bias(const float eye_source[3],const float car_source[3],float *scale);
#endif
