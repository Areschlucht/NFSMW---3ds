#include "mw_original_car_lights.h"
#include <math.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char *p)
{uint32_t b=word(p);float v;memcpy(&v,&b,4);return v;}
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static bool record(const unsigned char *p,MwOriginalCarLightRig *out)
{
    if(word(p+4)||word(p+40))return false;
    size_t n=0;for(;n<32&&p[8+n];n++){unsigned ch=p[8+n];if(!((ch>='A'&&ch<='Z')||(ch>='a'&&ch<='z')))return false;}
    if(!n||n==32)return false;
    for(size_t i=n;i<32;i++)if(p[8+i])return false;
    MwOriginalCarLightRig r={.source_address=word(p),.name=(const char *)p+8};
    if(r.source_address<0x80460f94||r.source_address>0x8046156c||(r.source_address-0x80460f94)%136)return false;
    for(unsigned i=0;i<4;i++){
        const unsigned char *s=p+44+i*28;MwOriginalShaperLight *l=r.lights+i;
        l->mode=word(s);if(l->mode>4)return false;
        l->theta=real(s+4);l->phi=real(s+8);l->scale=real(s+24);
        if(!isfinite(l->theta)||!isfinite(l->phi)||!isfinite(l->scale))return false;
        for(unsigned a=0;a<3;a++){l->rgb[a]=real(s+12+a*4);if(!isfinite(l->rgb[a]))return false;}
    }
    for(unsigned a=0;a<4;a++){r.position[a]=real(p+156+a*4);if(!isfinite(r.position[a]))return false;}
    r.override_slots=word(p+172);if(r.override_slots>4)return false;
    if(out)*out=r;
    return true;
}
bool mw_original_car_lights_open(MwOriginalCarLightRigs *out,const void *data,size_t bytes)
{
    if(!out||!data||bytes<272)return false;
    const unsigned char *p=data;uint32_t count=word(p+16);
    if(memcmp(p,"NLR1",4)||word(p+4)!=1||word(p+8)!=bytes||!count||count>12||word(p+20)!=176||word(p+24)||word(p+28)||
       bytes!=96+(size_t)count*176||word(p+12)!=crc(p+16,bytes-16))return false;
    for(uint32_t i=0;i<count;i++){
        if(!record(p+96+i*176,NULL))return false;
        for(uint32_t j=0;j<i;j++)if(word(p+96+i*176)==word(p+96+j*176)||!strcmp((const char *)p+104+i*176,(const char *)p+104+j*176))return false;
    }
    *out=(MwOriginalCarLightRigs){p,bytes,count};return true;
}
bool mw_original_car_lights_get(const MwOriginalCarLightRigs *r,uint32_t index,MwOriginalCarLightRig *out)
{return r&&r->data&&out&&index<r->count&&record(r->data+96+index*176,out);}
bool mw_original_car_lights_find(const MwOriginalCarLightRigs *r,const char *name,MwOriginalCarLightRig *out)
{
    if(!r||!r->data||!name||!out)return false;
    for(uint32_t i=0;i<r->count;i++)if(!strcmp((const char *)r->data+104+i*176,name))return record(r->data+96+i*176,out);
    return false;
}
bool mw_original_car_light_colours(const MwOriginalCarLightRig *r,float out[12])
{
    if(!r||!out)return false;
    float result[12];
    for(unsigned i=0;i<3;i++){
        const MwOriginalShaperLight *l=r->lights+i+1;if(!isfinite(l->scale))return false;
        for(unsigned a=0;a<3;a++){
            if(!isfinite(l->rgb[a]))return false;
            float value=l->rgb[a]*l->scale;value=value*255.f;value=value*0.0039215688593685626983642578125f;
            if(!isfinite(value))return false;
            result[i*4+a]=value;
        }
        result[i*4+3]=0;
    }
    memcpy(out,result,sizeof(result));return true;
}
