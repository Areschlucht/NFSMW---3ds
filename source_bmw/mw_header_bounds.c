#include "mw_header_bounds.h"
#include <float.h>
#include <math.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char *p)
{uint32_t bits=word(p);float f;memcpy(&f,&bits,4);return f;}
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
bool mw_header_bounds_open(MwHeaderBounds *out,const void *data,size_t bytes,uint32_t expected_scene)
{
    if(!out||!data||bytes<288||bytes>128+128*160)return false;
    const unsigned char *p=data;uint32_t count=word(p+20),flags=word(p+28);
    if(memcmp(p,"NHB1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||
       word(p+16)!=expected_scene||!count||count>128||word(p+24)!=160||
       !(flags&MW_HEADER_BOUNDS_SCENE_SELECTION)||flags&~3u||word(p+120)>=84||!word(p+124)||bytes!=128+(size_t)count*160)return false;
    MwHeaderBounds result={.data=p,.bytes=bytes,.count=count,.scene_crc=expected_scene,.flags=flags,
        .source_car_type=word(p+120),.car_info_crc=word(p+124),
        .minimum_source={FLT_MAX,FLT_MAX,FLT_MAX},.maximum_source={-FLT_MAX,-FLT_MAX,-FLT_MAX}};
    unsigned mapped=0;
    for(uint32_t i=0;i<count;i++){
        const unsigned char *r=p+128+i*160;size_t n=0;
        for(;n<64&&r[n];n++)if(!((r[n]>='A'&&r[n]<='Z')||(r[n]>='0'&&r[n]<='9')||r[n]=='_'))return false;
        if(!n||n==64)return false;
        for(size_t j=n;j<64;j++)if(r[j])return false;
        for(uint32_t j=0;j<i;j++)if(!memcmp(r,p+128+j*160,64))return false;
        uint32_t start=word(r+64),size=word(r+68),header=word(r+72),header_bytes=word(r+76),occurrences=word(r+136),role=word(r+140);
        if(!size||header_bytes<161||header<start||(uint64_t)header+header_bytes>(uint64_t)start+size||
           !occurrences||occurrences>128||role&~1u||word(r+144)||word(r+148)||word(r+152)||word(r+156))return false;
        mapped|=role;
        for(unsigned a=0;a<3;a++){
            float low=real(r+80+4*a),high=real(r+92+4*a);
            if(!isfinite(low)||!isfinite(high)||low>high)return false;
            if(low<result.minimum_source[a])result.minimum_source[a]=low;
            if(high>result.maximum_source[a])result.maximum_source[a]=high;
        }
    }
    if(!!(flags&MW_HEADER_BOUNDS_PROVISIONAL_TIRE)!=!!mapped)return false;
    for(unsigned a=0;a<3;a++){
        float low=real(p+32+4*a),high=real(p+44+4*a);
        if(memcmp(&low,result.minimum_source+a,4)||memcmp(&high,result.maximum_source+a,4))return false;
    }
    *out=result;return true;
}
