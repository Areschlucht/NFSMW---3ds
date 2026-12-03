#include "mw_original_sun.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char *p)
{uint32_t bits=word(p);float value;memcpy(&value,&bits,4);return value;}
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static bool record(const unsigned char *p,MwOriginalSunProfile *out)
{
    if(word(p+4)!=2||word(p+56)||word(p+60))return false;
    uint32_t key=~0u;size_t n=0;
    for(;n<24&&p[8+n];n++){
        unsigned ch=p[8+n];if(!((ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='_'))return false;
        key=key*33u+ch;
    }
    if(!n||n==24||key!=word(p))return false;
    for(size_t i=n;i<24;i++)if(p[8+i])return false;
    MwOriginalSunProfile v={.key=key,.name=(const char *)p+8};
    for(unsigned a=0;a<3;a++){
        v.position[a]=real(p+32+4*a);v.shadow_position[a]=real(p+44+4*a);
        if(!isfinite(v.position[a])||!isfinite(v.shadow_position[a]))return false;
    }
    if(out)*out=v;
    return true;
}
bool mw_original_sun_open(MwOriginalSun *out,const void *data,size_t bytes)
{
    if(!out||!data||bytes<160)return false;
    const unsigned char *p=data;uint32_t count=word(p+16);
    if(memcmp(p,"NSU1",4)||word(p+4)!=1||word(p+8)!=bytes||!count||count>64||
       word(p+20)!=64||word(p+24)||word(p+28)||bytes!=96+(size_t)count*64||word(p+12)!=crc(p+16,bytes-16))return false;
    for(uint32_t i=0;i<count;i++){
        if(!record(p+96+i*64,NULL))return false;
        for(uint32_t j=0;j<i;j++)if(word(p+96+i*64)==word(p+96+j*64))return false;
    }
    *out=(MwOriginalSun){p,bytes,count};return true;
}
bool mw_original_sun_get(const MwOriginalSun *sun,uint32_t index,MwOriginalSunProfile *out)
{return sun&&sun->data&&out&&index<sun->count&&record(sun->data+96+index*64,out);}
bool mw_original_sun_find(const MwOriginalSun *sun,uint32_t key,MwOriginalSunProfile *out)
{
    if(!sun||!sun->data||!out)return false;
    for(uint32_t i=0;i<sun->count;i++)if(word(sun->data+96+i*64)==key)return record(sun->data+96+i*64,out);
    return false;
}
bool mw_original_sun_shadow_direction(const MwOriginalSunProfile *p,const float car[3],float out[3])
{
    if(!p||!car||!out)return false;
    float d[3];for(unsigned a=0;a<3;a++){
        if(!isfinite(p->shadow_position[a])||!isfinite(car[a]))return false;
        d[a]=p->shadow_position[a]-car[a];if(!isfinite(d[a]))return false;
    }
    float yy=d[1]*d[1],xy=fmaf(d[0],d[0],yy),length2=fmaf(d[2],d[2],xy);
    if(!isfinite(length2))return false;
    float length=mw_gekko_sqrt_newton2(length2),result[3]={1,0,0};
    if(length!=0){float inv=1.0f/length;for(unsigned a=0;a<3;a++)result[a]=d[a]*inv;}
    memcpy(out,result,sizeof(result));return true;
}
