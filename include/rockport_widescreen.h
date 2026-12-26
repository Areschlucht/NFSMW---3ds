#ifndef ROCKPORT_WIDESCREEN_H
#define ROCKPORT_WIDESCREEN_H

/* FEng emits a 640x480 canvas. Expand wide artwork across the 400x240
 * display. Move smaller objects as units so lettering and icons retain
 * their aspect ratio, including while sliding across the screen. */
typedef struct { float scale, offset; } RockportLayoutX;
static inline RockportLayoutX rockport_layout_x(float left,float right,int artwork)
{
    float blend=artwork?(right-left-520.f)/120.f:0.f;
    if(blend<0)blend=0;
    if(blend>1)blend=1;
    blend=blend*blend*(3.f-2.f*blend);
    return (RockportLayoutX){.5f+.125f*blend,(left+right)*.0625f*(1.f-blend)};
}
#endif
