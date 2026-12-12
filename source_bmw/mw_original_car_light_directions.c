#include "mw_original_car_light_directions.h"
#include <math.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char *p)
{uint32_t b=word(p);float v;memcpy(&v,&b,4);return v;}
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static bool record(const unsigned char *p,MwOriginalCarLightDirectionProfile *out)
{
    if(word(p+4))return false;
    uint32_t hash=~0u;size_t n=0;
    for(;n<24&&p[8+n];n++){unsigned ch=p[8+n];if(ch<'A'||ch>'Z')return false;hash=hash*33+ch;}
    if(!n||n==24||hash!=word(p))return false;
    for(size_t i=n;i<24;i++)if(p[8+i])return false;
    MwOriginalCarLightDirectionProfile r={.sun_key=hash,.name=(const char *)p+8};
    for(unsigned i=0;i<4;i++){
        float norm=0;
        for(unsigned a=0;a<3;a++){
            float value=real(p+32+i*12+a*4);if(!isfinite(value))return false;
            if(i)r.direction[i-1][a]=value;else r.sun_direction[a]=value;
            norm+=value*value;
        }
        if(norm<.999f||norm>1.001f)return false;
    }
    for(unsigned i=0;i<3;i++)for(unsigned a=0;a<4;a++){
        r.colour[i][a]=real(p+80+i*16+a*4);if(!isfinite(r.colour[i][a])||(a==3&&r.colour[i][a]!=0))return false;
    }
    if(out)*out=r;
    return true;
}
bool mw_original_car_light_directions_open(MwOriginalCarLightDirections *out,const void *data,size_t bytes)
{
    if(!out||!data||bytes<224)return false;
    const unsigned char *p=data;uint32_t count=word(p+16);
    if(memcmp(p,"NLD1",4)||word(p+4)!=1||word(p+8)!=bytes||!count||count>2||word(p+20)!=128||word(p+24)||word(p+28)||
       bytes!=96+(size_t)count*128||word(p+12)!=crc(p+16,bytes-16))return false;
    for(uint32_t i=0;i<count;i++){
        if(!record(p+96+i*128,NULL))return false;
        for(uint32_t j=0;j<i;j++)if(word(p+96+i*128)==word(p+96+j*128))return false;
    }
    *out=(MwOriginalCarLightDirections){p,bytes,count};return true;
}
bool mw_original_car_light_directions_get(const MwOriginalCarLightDirections *r,uint32_t index,MwOriginalCarLightDirectionProfile *out)
{return r&&r->data&&out&&index<r->count&&record(r->data+96+index*128,out);}
bool mw_original_car_light_directions_find(const MwOriginalCarLightDirections *r,uint32_t key,MwOriginalCarLightDirectionProfile *out)
{
    if(!r||!r->data||!out)return false;
    for(uint32_t i=0;i<r->count;i++)if(word(r->data+96+i*128)==key)return record(r->data+96+i*128,out);
    return false;
}
