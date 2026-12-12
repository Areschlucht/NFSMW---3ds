#ifndef MW_CAR_HARMONIC_CONTEXT_H
#define MW_CAR_HARMONIC_CONTEXT_H
#include "mw_original_car_harmonic.h"
/* Model matrix in original eMatrix4 memory layout, not a platform GPU matrix.
 * Source inverse is transpose of the rotational basis with other slots zero;
 * caller must supply the actual source transform. No generic inverse fallback. */
bool mw_car_harmonic_local_context(MwCarHarmonicContext *out,
    const MwCarHarmonicContext *world,const float source_model_matrix[16],
    const float camera_world[3],bool frontend);
#endif
