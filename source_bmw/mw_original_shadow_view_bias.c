#include "mw_original_shadow_view_bias.h"
#include "mw_gekko_math.h"
#include <math.h>
bool mw_original_shadow_view_bias(const float eye[3],const float car[3],float *out)
{
    if(!eye||!car||!out)return false;
    for(unsigned i=0;i<3;i++)if(!isfinite(eye[i])||!isfinite(car[i]))return false;
    /* bDistBetween8006098C: Y square, fused X square/add, fused Z square/add,
       then the original Gekko estimate and two Newton refinements. */
    float y=eye[1]-car[1],x=eye[0]-car[0],z=eye[2]-car[2];
    float square=fmaf(z,z,fmaf(x,x,y*y));
    if(!isfinite(square))return false;
    float distance=mw_gekko_sqrt_newton2(square);
    if(!isfinite(distance)||distance==0)return false;
    float numerator=distance-.25f;
    float scale=numerator/distance;
    if(!isfinite(scale))return false;
    *out=scale;return true;
}
