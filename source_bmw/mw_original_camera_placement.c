#include "mw_original_camera_placement.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static void cross(float out[3],const float a[3],const float b[3])
{
    out[0]=fmaf(a[1],b[2],-(a[2]*b[1]));out[1]=fmaf(a[2],b[0],-(a[0]*b[2]));out[2]=fmaf(a[0],b[1],-(a[1]*b[0]));
}
bool mw_original_camera_space(const float direction[3],const float position[3],float matrix[16])
{
    if(!direction||!position||!matrix)return false;
    for(unsigned a=0;a<3;a++)if(!isfinite(direction[a])||!isfinite(position[a]))return false;
    float v[3];memcpy(v,direction,12);
    float square=v[1]*v[1];square=fmaf(v[0],v[0],square);square=fmaf(v[2],v[2],square);
    if(!isfinite(square))return false;
    float length=mw_gekko_sqrt_newton2(square);
    if(length!=0){float reciprocal=1/length;for(unsigned a=0;a<3;a++)v[a]*=reciprocal;}
    else{v[0]=1;v[1]=v[2]=0;}
    float m[16]={0},left[3],up[3];const float vertical[3]={0,0,1};
    cross(left,vertical,v);cross(up,v,left);memcpy(m,v,12);memcpy(m+4,left,12);memcpy(m+8,up,12);memcpy(m+12,position,12);m[15]=1;
    memcpy(matrix,m,sizeof m);return true;
}
bool mw_original_camera_fov(float turns,const unsigned char table[514],uint16_t *out)
{
    if(!table||!out||!isfinite(turns)||turns<0||turns>=32768)return false;
    uint16_t half=(uint16_t)(((uint32_t)(int32_t)turns>>1)&32767);
    float sine=mw_original_camera_sine(half),cosine=mw_original_camera_sine((uint16_t)(half+0x4000));
    float tangent=sine/cosine,ratio;unsigned result;
    if(tangent<1){
        ratio=tangent;float scaled=ratio*65536;unsigned fixed=(unsigned)(int32_t)scaled,index=fixed>>8,fraction=fixed&255;
        unsigned low=table[index*2]|(unsigned)table[index*2+1]<<8,high=table[index*2+2]|(unsigned)table[index*2+3]<<8;
        result=low+((high-low)*fraction>>8);
    }else if(tangent>1){
        ratio=1/tangent;float scaled=ratio*65536;unsigned fixed=(unsigned)(int32_t)scaled,index=fixed>>8,fraction=fixed&255;
        unsigned low=table[index*2]|(unsigned)table[index*2+1]<<8,high=table[index*2+2]|(unsigned)table[index*2+3]<<8;
        result=16384-(low+((high-low)*fraction>>8));
    }else result=8192;
    *out=(uint16_t)(result*2);return true;
}
float mw_original_camera_sine(uint16_t angle)
{
    /* Original single-precision polynomial, including its range reduction
       and fused multiply-add ordering. These are arithmetic coefficients,
       not authored camera profile/tuning data. */
    float x=(float)angle*0x1.921fb6p-14f,sign=1;
    if(x>=0x1.2d97c8p+2f)x=x-0x1.921fb6p+2f;
    else if(x>=0x1.921fb6p+0f){x=x-0x1.921fb6p+1f;sign=-1;}
    float x2=x*x,x3=x*x2,x5=x3*x2;
    float result=x-x3*0x1.555556p-3f;
    float x7=x5*x2,term=x7*0x1.a01a02p-13f;
    result=fmaf(x5,0x1.111112p-7f,result);
    float x9=x7*x2;
    result=result-term;result=fmaf(x9,0x1.71de3ap-19f,result);
    return result*sign;
}
static float clamp(float value,float low,float high)
{float a=value-low;value=a>=0?value:low;float b=high-value;return b>=0?value:high;}
bool mw_original_camera_placement(const MwOriginalCameraProfileCache *p,unsigned mode,
    const MwOriginalCameraTuning *t,const float accel[3],float lag,float lateral,float height,
    MwOriginalCameraPlacement *out)
{
    if(!p||!t||!accel||!out||mode>=7||!isfinite(lag)||!isfinite(lateral)||!isfinite(height))return false;
    bool chase=mode>=2;float sine=mw_original_camera_sine(p->angle_turns);
    float cosine=mw_original_camera_sine((uint16_t)(p->angle_turns+0x4000));
    if(cosine==0)return false;
    float slope=sine/cosine;
    float look_forward=chase?0:lag+1;
    float look_height=chase?fmaf(slope,lag,height):height-slope;
    MwOriginalCameraPlacement n;
    for(unsigned a=0;a<3;a++){
        /* sample+40/50/60 are eye scale/min/max;
           sample+70/80/90 are look scale/min/max. */
        if(!isfinite(accel[a])||!isfinite(t->vector[3][a])||!isfinite(t->vector[4][a])||
           !isfinite(t->vector[5][a])||!isfinite(t->vector[6][a])||
           !isfinite(t->vector[7][a])||!isfinite(t->vector[8][a]))return false;
        float eye=clamp(t->vector[3][a]*accel[a],t->vector[4][a],t->vector[5][a]);
        float look=clamp(t->vector[6][a]*accel[a],t->vector[7][a],t->vector[8][a]);
        n.eye[a]=eye+(a==0?lag:a==1?lateral:height);
        n.look[a]=look+(a==0?look_forward:a==1?0:look_height);
        if(!isfinite(n.eye[a])||!isfinite(n.look[a]))return false;
    }
    *out=n;return true;
}
