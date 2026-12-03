#include "mw_original_fog.h"
#include <math.h>
#include <string.h>

_Static_assert(sizeof(MwOriginalFogParams)==20,"Original eFogParams size");
static bool params_valid(const MwOriginalFogParams *p)
{
    return p&&isfinite(p->start)&&isfinite(p->end)&&isfinite(p->intensity)&&isfinite(p->falloff_y);
}
bool mw_original_fog_setup(const MwOriginalFogRegion *r,const MwOriginalFogParams *previous,MwOriginalFogParams *out)
{
    if(!r||!out||!params_valid(previous)||!isfinite(r->falloff)||!isfinite(r->falloff_x)||
       !isfinite(r->falloff_y)||!isfinite(r->distance_start)||!isfinite(r->distance_power))return false;
    float remaining=1.0f-r->falloff;
    float power=r->distance_power*remaining;
    float strength=power+power;
    if(!isfinite(strength))return false;
    MwOriginalFogParams p=*previous;
    if(strength<=9.9999997473787516356e-6f)p.intensity=0;
    else {
        p.start=30.0f/strength;p.end=200.0f/strength;
        p.intensity=(float)(r->distance_color>>24)*1.5f;
        p.falloff_y=r->falloff_y;
        p.color[0]=(unsigned char)r->distance_color;
        p.color[1]=(unsigned char)(r->distance_color>>8);
        p.color[2]=(unsigned char)(r->distance_color>>16);
        if(!params_valid(&p))return false;
    }
    *out=p;return true;
}
bool mw_original_fog_gx(const MwOriginalFogParams *p,bool enabled,MwOriginalFogGx *out)
{
    if(!out||!params_valid(p))return false;
    MwOriginalFogGx result={.type=enabled?2u:0u,.start=enabled?p->start:0.0f,
        .end=enabled?p->end:1.0f,.near_z=enabled?1.0f:0.10000000149011611938f,
        .far_z=enabled?p->intensity:1.0f};
    memcpy(result.color,p->color,4);*out=result;return true;
}
