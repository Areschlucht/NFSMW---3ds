#include "mw_upgrade_blend.h"
#include <assert.h>
#include <math.h>
#include <string.h>
int main(void){
    MwUpgradePlan p;
    assert(mw_upgrade_plan(0,1,2,3,&p)&&p.action==MW_UPGRADE_BLEND&&p.fraction==.5f&&p.lower_index==1&&p.upper_index==2);
    assert(mw_upgrade_plan(0,1,1,2,&p)&&p.fraction==1&&p.lower_index==0&&p.upper_index==1&&p.use_upper_directly);
    assert(mw_upgrade_plan(1,1,1,0,&p)&&p.action==MW_UPGRADE_UNCHANGED);
    assert(mw_upgrade_plan(1,-2,1,0,&p)&&p.action==MW_UPGRADE_DOWNGRADE&&p.level==-2);
    MwUpgradePlan saved=p;
    assert(!mw_upgrade_plan(0,2,1,3,&p)&&!memcmp(&p,&saved,sizeof(p)));
    assert(!mw_upgrade_plan(0,1,1,1,&p)&&!memcmp(&p,&saved,sizeof(p)));
    /* BL2's authored engine preset3 has maximum1: choose normalized1,
       never reference-array element3. */
    assert(mw_upgrade_preset_plan(0,3,1,3,&p)&&p.level==1&&p.fraction==1&&p.upper_index==2);
    assert(mw_upgrade_preset_plan(0,3,0,0,&p)&&p.action==MW_UPGRADE_UNCHANGED);
    float low=10,high=40,value=-1;assert(mw_upgrade_blend_float(&low,&high,.5f,&value)&&value==25);
    assert(mw_upgrade_blend_float(NULL,&high,.25f,&value)&&value==10);
    assert(mw_upgrade_blend_float(NULL,NULL,.75f,&value)&&value==0);
    value=123;assert(!mw_upgrade_blend_float(&low,&high,NAN,&value)&&value==123);
    int32_t a=-7,b=-2,result=99;assert(mw_upgrade_blend_int(&a,&b,.5f,&result)&&result==-4);
    a=INT32_MAX;result=99;assert(!mw_upgrade_blend_int(&a,&a,1,&result)&&result==99);
    float axles[2]={10,20},upper[2]={30,40};
    assert(mw_upgrade_blend_axles(axles,upper,.5f,axles)&&axles[0]==20&&axles[1]==30);
    float bad[2]={10,NAN};float out[2]={123,456};
    assert(!mw_upgrade_blend_axles(bad,upper,.5f,out)&&out[0]==123&&out[1]==456);
    return 0;
}
