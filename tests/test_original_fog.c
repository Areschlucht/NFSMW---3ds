#include "mw_original_fog.h"
#include <assert.h>
#include <math.h>
#include <string.h>
int main(void)
{
    MwOriginalFogRegion region={.falloff=.62f,.falloff_x=.31f,.falloff_y=1.3f,
        .distance_start=212,.distance_power=.74f,.distance_color=0x806e694b};
    MwOriginalFogParams old={.start=2,.end=3,.intensity=4,.falloff_y=5,.color={1,2,3,7}},p;
    assert(mw_original_fog_setup(&region,&old,&p));
    assert(p.start>53&&p.start<54&&p.end>355&&p.end<356&&p.intensity==192&&p.falloff_y==1.3f);
    assert(p.color[0]==75&&p.color[1]==105&&p.color[2]==110&&p.color[3]==7);
    MwOriginalFogGx gx;
    assert(mw_original_fog_gx(&p,true,&gx)&&gx.type==2&&gx.start==p.start&&gx.end==p.end&&gx.near_z==1&&gx.far_z==192);
    assert(mw_original_fog_gx(&p,false,&gx)&&gx.type==0&&gx.start==0&&gx.end==1&&gx.near_z==.1f&&gx.far_z==1);
    assert(!memcmp(gx.color,p.color,4));
    region=(MwOriginalFogRegion){0};
    assert(mw_original_fog_setup(&region,&old,&p));
    MwOriginalFogParams zero=old;zero.intensity=0;assert(!memcmp(&zero,&p,sizeof(p)));
    assert(mw_original_fog_setup(&region,&p,&p));assert(!memcmp(&zero,&p,sizeof(p)));
    unsigned char saved[sizeof(p)];memcpy(saved,&p,sizeof(p));
    assert(!mw_original_fog_setup(NULL,&old,&p)&&!memcmp(saved,&p,sizeof(p)));
    assert(!mw_original_fog_setup(&region,NULL,&p)&&!memcmp(saved,&p,sizeof(p)));
    assert(!mw_original_fog_setup(&region,&old,NULL));
    region.distance_power=NAN;assert(!mw_original_fog_setup(&region,&old,&p)&&!memcmp(saved,&p,sizeof(p)));
    region.distance_power=INFINITY;assert(!mw_original_fog_setup(&region,&old,&p));
    region.distance_power=3.4e38f;region.falloff=-2;assert(!mw_original_fog_setup(&region,&old,&p));
    old.intensity=NAN;assert(!mw_original_fog_gx(&old,true,&gx));
    assert(!mw_original_fog_gx(NULL,true,&gx)&&!mw_original_fog_gx(&p,true,NULL));
    return 0;
}
