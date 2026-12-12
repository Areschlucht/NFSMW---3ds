#include "mw_feng_math.h"
#include "mw_original_camera_placement.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>

enum { HEADER=64,RECORDS=209,STRIDE=8,TOTAL=HEADER+RECORDS*STRIDE };
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static unsigned half(const unsigned char *p){return (unsigned)p[0]|(unsigned)p[1]<<8;}
static float number(const unsigned char *p)
{uint32_t u=word(p);float f;memcpy(&f,&u,4);return f;}
static float f32(float value){volatile float rounded=value;return rounded;}
static uint32_t crc(const unsigned char *p,size_t size)
{
    uint32_t value=~0u;
    while(size--){value^=*p++;for(unsigned i=0;i<8;i++)value=value>>1^(0xedb88320u&-(value&1u));}
    return ~value;
}
static bool source(const unsigned char *p)
{
    const char *sha="33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166";
    for(unsigned i=0;i<32;i++){
        unsigned a=(unsigned char)sha[i*2],b=(unsigned char)sha[i*2+1];
        a=a>='a'?a-'a'+10:a-'0';b=b>='a'?b-'a'+10:b-'0';
        if(p[i]!=a*16+b)return false;
    }
    return true;
}
bool mw_feng_math_open(MwFengMathPack *out,const void *bytes,size_t size)
{
    if(!out||!bytes||size!=TOTAL)return false;
    const unsigned char *p=bytes;
    if(memcmp(p,"NMT1",4)||word(p+4)!=1||word(p+8)!=size||
       word(p+12)!=crc(p+16,size-16)||word(p+16)!=RECORDS||
       word(p+20)!=HEADER||word(p+24)!=STRIDE||word(p+28)||!source(p+32))return false;
    unsigned previous=0;
    for(unsigned i=0;i<RECORDS;i++){
        const unsigned char *r=p+HEADER+i*STRIDE;unsigned angle=half(r);float slope=number(r+4);
        if(r[2]||r[3]||angle>16384||angle<previous||!isfinite(slope)||
           (i<RECORDS-1&&slope<=0))return false;
        previous=angle;
    }
    *out=(MwFengMathPack){p,size};return true;
}
bool mw_feng_math_asin(const MwFengMathPack *pack,float x,uint16_t *out)
{
    if(!pack||!pack->data||pack->bytes!=TOTAL||!out||!isfinite(x)||x< -1||x>1)return false;
    bool negative=x<0;if(negative)x=-x;
    if(x>=1){*out=(uint16_t)(negative?0xc000:0x4000);return true;}
    unsigned fixed=(unsigned)(int32_t)f32(x*65536),step=32768,boundary=32768,segment=0;
    if(fixed>=step){
        do{step>>=1;segment++;boundary+=step;}while(fixed>=boundary&&segment<=10);
    }
    unsigned base=boundary-step,sub=(fixed-base)>>(11-segment);
    unsigned index=segment*16+sub;
    if(index>=RECORDS)return false;
    base+=sub*(step>>4);
    const unsigned char *record=pack->data+HEADER+index*STRIDE;
    float residual=f32(x-f32((float)base*0x1p-16f));
    float correction=f32(f32(residual*number(record+4))*65536);
    if(!isfinite(correction)||correction< -2147483648.f||correction>=2147483648.f)return false;
    unsigned angle=(half(record)+(uint32_t)(int32_t)correction)&65535u;
    *out=(uint16_t)(negative?(-angle&65535u):angle);return true;
}
bool mw_feng_math_arc_cosine(float x,float *out,void *context)
{
    uint16_t angle;
    if(!out||!mw_feng_math_asin(context,x,&angle))return false;
    *out=f32((float)((16384u-angle)&65535u)*9.58738019107841e-05f);return true;
}
bool mw_feng_math_sine(float x,float *out,void *context)
{
    (void)context;
    if(!out||!isfinite(x)||fabsf(x)>400)return false;
    uint16_t angle=(uint16_t)(int32_t)f32(x*10430.3779296875f);
    float result=mw_original_camera_sine(angle);
    if(!isfinite(result))return false;
    *out=result;return true;
}
bool mw_feng_math_square_root(float x,float *out,void *context)
{
    (void)context;
    if(!out||!isfinite(x)||x<0)return false;
    float result=mw_gekko_sqrt_newton2(x);
    if(!isfinite(result))return false;
    *out=result;return true;
}
bool mw_feng_math_bind(const MwFengMathPack *pack,MwFengKeyMath *out)
{
    if(!pack||!pack->data||pack->bytes!=TOTAL||!out)return false;
    *out=(MwFengKeyMath){mw_feng_math_arc_cosine,mw_feng_math_sine,mw_feng_math_square_root,(void *)pack};
    return true;
}
