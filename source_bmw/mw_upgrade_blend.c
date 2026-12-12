#include "mw_upgrade_blend.h"
#include <math.h>
static float f32(float value){volatile float result=value;return result;}
bool mw_upgrade_plan(int32_t current,int32_t requested,int32_t maximum,uint32_t references,MwUpgradePlan *out){
    if(!out)return false;
    MwUpgradePlan next={.action=MW_UPGRADE_UNCHANGED,.level=current};
    if(current==requested){*out=next;return true;}
    next.level=requested;
    if(requested<=0){next.action=MW_UPGRADE_DOWNGRADE;*out=next;return true;}
    if(maximum<=0||requested>maximum||references<=1)return false;
    next.action=MW_UPGRADE_BLEND;
    next.fraction=f32((float)requested/(float)maximum);
    next.lower_index=references==3?1:0;next.upper_index=references==3?2:1;
    next.use_upper_directly=next.fraction>=1;
    *out=next;return true;
}
bool mw_upgrade_preset_plan(int32_t current,int32_t preset,int32_t maximum,uint32_t references,MwUpgradePlan *out){
    if(!out)return false;
    /* ApplyPreset skips this category if GetMaxLevel<=0. */
    if(maximum<=0){*out=(MwUpgradePlan){.action=MW_UPGRADE_UNCHANGED,.level=current};return true;}
    return mw_upgrade_plan(current,preset<maximum?preset:maximum,maximum,references,out);
}
static bool blend(float low,float high,float fraction,float *out){
    if(!out||!isfinite(low)||!isfinite(high)||!isfinite(fraction))return false;
    float value=fmaf(low,f32(1-fraction),f32(high*fraction));
    if(!isfinite(value))return false;
    *out=value;return true;
}
bool mw_upgrade_blend_float(const float *low,const float *high,float fraction,float *out){
    return blend(low?*low:0,high?*high:0,fraction,out);
}
bool mw_upgrade_blend_int(const int32_t *low,const int32_t *high,float fraction,int32_t *out){
    float value;
    if(!out||!blend(low?(float)*low:0,high?(float)*high:0,fraction,&value)||
       value< -2147483648.f||value>=2147483648.f)return false;
    *out=(int32_t)value;return true;
}
bool mw_upgrade_blend_axles(const float low[2],const float high[2],float fraction,float out[2]){
    float values[2];if(!out)return false;
    for(unsigned i=0;i<2;i++)if(!blend(low?low[i]:0,high?high[i]:0,fraction,values+i))return false;
    out[0]=values[0];out[1]=values[1];return true;
}
