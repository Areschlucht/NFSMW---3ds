#include "mw_frontend_camera_pose.h"
#include "mw_original_camera_placement.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <stdint.h>
#include <string.h>
static float f32(float value){volatile float result=value;return result;}
/* eSin8010B0FC, distinct from bSin's polynomial. */
static float scene_sine(float x)
{
    const float tau=6.2831854820251465f,pi=3.1415927410125732f;
    while(x>tau)x=f32(x-tau);
    while(x<0)x=f32(x+tau);
    float sign=1;
    if(x>=pi){x=f32(x-pi);sign=-1;}
    if(x>=1.5707963705062866f)x=f32(pi-x);
    float square=f32(x*x),cube=f32(x*square);
    float value=fmaf(cube,-.16666656732559204f,x);
    float fifth=f32(cube*square),seventh=f32(fifth*square),ninth=f32(seventh*square);
    value=fmaf(fifth,.008333025500178337f,value);
    value=fmaf(seventh,-.00019807413627859205f,value);
    value=fmaf(ninth,2.601886990305502e-06f,value);
    return f32(value*sign);
}
static uint16_t source_angle(float degrees)
{return (uint16_t)((int32_t)f32(degrees*65536.f)/360);}
static void scene_sincos(uint16_t angle,float *sine,float *cosine)
{
    float radians=f32((float)angle*9.58738019107841e-05f);
    *sine=scene_sine(radians);
    *cosine=scene_sine(fmaf(90.f,.01745329424738884f,radians));
}
bool mw_frontend_camera_pose(const float data[8],float eye[3],float target[3],float up[3])
{
    if(!data||!eye||!target||!up)return false;
    for(unsigned i=0;i<8;i++)if(!isfinite(data[i]))return false;
    if(fabsf(data[0])>32767||fabsf(data[1])>32767||fabsf(data[3])>32767||data[2]<=0)return false;
    float sv,cv,sh,ch;
    scene_sincos(source_angle(data[0]),&sv,&cv);
    scene_sincos(source_angle(data[1]),&sh,&ch);
    float e[3]={f32(-data[2]*f32(sh*sv)),f32(-data[2]*f32(ch*sv)),f32(-data[2]*cv)};
    /* Matrix concatenation sums the zero terms before publishing translation. */
    for(unsigned i=0;i<3;i++)if(e[i]==0)e[i]=0;
    float axis[3];for(unsigned i=0;i<3;i++)axis[i]=f32(data[5+i]-e[i]);
    float square=f32(axis[1]*axis[1]);square=fmaf(axis[0],axis[0],square);square=fmaf(axis[2],axis[2],square);
    if(!isfinite(square))return false;
    float length=mw_gekko_sqrt_newton2(square);
    if(length!=0){float reciprocal=f32(1.f/length);for(unsigned i=0;i<3;i++)axis[i]=f32(axis[i]*reciprocal);}
    else{axis[0]=1;axis[1]=axis[2]=0;}
    uint16_t bank=source_angle(data[3]);
    float sine=mw_original_camera_sine(bank),cosine=mw_original_camera_sine((uint16_t)(bank+0x4000));
    float one=f32(1-cosine),x=f32(one*axis[0]),y=f32(one*axis[1]),z=f32(one*axis[2]);
    float u[3]={f32(f32(x*axis[2])-f32(sine*axis[1])),f32(f32(y*axis[2])+f32(axis[0]*sine)),fmaf(z,axis[2],cosine)};
    for(unsigned i=0;i<3;i++)if(u[i]==0)u[i]=0;
    for(unsigned i=0;i<3;i++)if(!isfinite(e[i])||!isfinite(u[i]))return false;
    memcpy(eye,e,sizeof e);memcpy(target,data+5,sizeof e);memcpy(up,u,sizeof u);return true;
}
