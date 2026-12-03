#include "mw_car_harmonic_materials.h"
#include <math.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char *p)
{uint32_t b=word(p);float v;memcpy(&v,&b,4);return v;}
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static bool record(const unsigned char *p,MwCarHarmonicMaterialRow *out)
{
    if(!word(p)||word(p+124))return false;
    size_t n=0;for(;n<32&&p[4+n];n++){unsigned c=p[4+n];if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))return false;}
    if(!n||n==32)return false;
    for(size_t i=n;i<32;i++)if(p[4+i])return false;
    MwCarHarmonicMaterialRow r={.name=(const char *)p+4,.material={.key=word(p)}};
    for(unsigned i=0;i<18;i++){r.material.cache[i]=real(p+36+i*4);if(!isfinite(r.material.cache[i]))return false;}
    for(unsigned i=0;i<4;i++)r.state[i]=word(p+108+i*4);
    if(out)*out=r;
    return true;
}
bool mw_car_harmonic_materials_open(MwCarHarmonicMaterials *out,const void *data,size_t bytes)
{
    if(!out||!data||bytes<224)return false;
    const unsigned char *p=data;uint32_t count=word(p+16);
    if(memcmp(p,"NHM1",4)||word(p+4)!=1||word(p+8)!=bytes||!count||count>256||word(p+20)!=128||word(p+24)||word(p+28)||
       bytes!=96+(size_t)count*128||word(p+12)!=crc(p+16,bytes-16))return false;
    for(uint32_t i=0;i<count;i++){
        if(!record(p+96+i*128,NULL))return false;
        for(uint32_t j=0;j<i;j++)if(word(p+96+i*128)==word(p+96+j*128)||!strcmp((const char *)p+100+i*128,(const char *)p+100+j*128))return false;
    }
    *out=(MwCarHarmonicMaterials){p,bytes,count};return true;
}
bool mw_car_harmonic_materials_get(const MwCarHarmonicMaterials *m,uint32_t index,MwCarHarmonicMaterialRow *out)
{return m&&m->data&&out&&index<m->count&&record(m->data+96+index*128,out);}
bool mw_car_harmonic_materials_find(const MwCarHarmonicMaterials *m,uint32_t key,MwCarHarmonicMaterialRow *out)
{
    if(!m||!m->data||!out||!key)return false;
    for(uint32_t i=0;i<m->count;i++)if(word(m->data+96+i*128)==key)return record(m->data+96+i*128,out);
    return false;
}
