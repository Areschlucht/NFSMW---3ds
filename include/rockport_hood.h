#ifndef ROCKPORT_HOOD_H
#define ROCKPORT_HOOD_H
#include <math.h>
#include <stdint.h>
#include <stdbool.h>

/* IMG_0872 shows the Punto hood tip at the bottom edge. Aim that edge
 * 22 pixels higher on the 240-line display. Use the live vertical FOV
 * so changes in speed don't change the intended amount of hood. */
static inline void rockport_hood_frame(uint32_t ecar,bool hood,bool rear,float fov,
    const float eye[3],float target[3],const float up[3])
{
    if(ecar!=0xa6ee7a11u||!hood||rear||!(fov>0 && fov<179))return;
    float length2=0;
    for(int i=0;i<3;i++){
        float d=target[i]-eye[i];
        length2+=d*d;
    }
    float t=tanf(fov*.00872664626f);
    /* tan(halfFov - atan(98/120 * tan(halfFov))) */
    float drop=sqrtf(length2)*22*t/(120+98*t*t);
    for(int i=0;i<3;i++)target[i]-=drop*up[i];
}
#endif
