#include "mw_original_visual_look.h"
#include <math.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char *p)
{uint32_t bits=word(p);float value;memcpy(&value,&bits,4);return value;}
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static bool record(const unsigned char *p,MwOriginalVisualLook *out)
{
    if(!word(p)||word(p+4)!=1)return false;
    size_t n=0;for(;n<24&&p[8+n];n++){unsigned ch=p[8+n];if(!((ch>='a'&&ch<='z')||ch=='_'))return false;}
    if(!n||n==24)return false;
    for(size_t i=n;i<24;i++)if(p[8+i])return false;
    for(size_t i=256;i<272;i++)if(p[i])return false;
    MwOriginalVisualLook v={.key=word(p),.name=(const char *)p+8};
    for(unsigned i=0;i<16;i++){
        v.black_curve[i]=real(p+32+4*i);v.colour_curve[i]=real(p+96+4*i);v.detail_curve[i]=real(p+160+4*i);
        if(!isfinite(v.black_curve[i])||!isfinite(v.colour_curve[i])||!isfinite(v.detail_curve[i]))return false;
    }
    for(unsigned i=0;i<4;i++){v.colour_tint[i]=real(p+224+4*i);if(!isfinite(v.colour_tint[i])||fabsf(v.colour_tint[i])>64)return false;}
    v.black_intensity=real(p+240);v.colour_intensity=real(p+244);v.desaturation=real(p+248);v.detail_intensity=real(p+252);
    if(!isfinite(v.black_intensity)||!isfinite(v.colour_intensity)||!isfinite(v.desaturation)||!isfinite(v.detail_intensity)||
       fabsf(v.black_intensity)>64||fabsf(v.colour_intensity)>64||fabsf(v.desaturation)>64||fabsf(v.detail_intensity)>64)return false;
    for(unsigned i=1;i<16;i+=4)if(fabsf(v.black_curve[i])>64||fabsf(v.colour_curve[i])>64||fabsf(v.detail_curve[i])>64)return false;
    if(out)*out=v;
    return true;
}
bool mw_original_visual_looks_open(MwOriginalVisualLooks *out,const void *data,size_t bytes)
{
    if(!out||!data||bytes<368)return false;
    const unsigned char *p=data;uint32_t count=word(p+16);
    if(memcmp(p,"NVL1",4)||word(p+4)!=1||word(p+8)!=bytes||!count||count>64||word(p+20)!=272||word(p+24)||word(p+28)||
       bytes!=96+(size_t)count*272||word(p+12)!=crc(p+16,bytes-16))return false;
    for(uint32_t i=0;i<count;i++){
        const unsigned char *r=p+96+i*272;if(!record(r,NULL))return false;
        for(uint32_t j=0;j<i;j++)if(word(r)==word(p+96+j*272)||!strcmp((const char *)r+8,(const char *)p+104+j*272))return false;
    }
    *out=(MwOriginalVisualLooks){p,bytes,count};return true;
}
bool mw_original_visual_look_get(const MwOriginalVisualLooks *v,uint32_t index,MwOriginalVisualLook *out)
{return v&&v->data&&out&&index<v->count&&record(v->data+96+index*272,out);}
bool mw_original_visual_look_select(const MwOriginalVisualLooks *v,unsigned state,unsigned tod,MwOriginalVisualLook *out)
{
    if(!v||!v->data||!out||(state!=1&&state!=2))return false;
    const char *name=state==1?"copcam":tod==0?"default":"sunset";
    for(uint32_t i=0;i<v->count;i++){const unsigned char *p=v->data+96+i*272;if(!strcmp((const char *)p+8,name))return record(p,out);}return false;
}
bool mw_original_visual_curve(const float m[16],float t,float *out)
{
    if(!m||!out||!isfinite(t))return false;
    for(unsigned i=1;i<16;i+=4)if(!isfinite(m[i]))return false;
    float u=1.f-t,a=u*3.f;a=t*a;a=a*u;a=a*m[5];
    float b=u*u,c=t*3.f;b=b*u;c=t*c;
    b=fmaf(b,m[1],a);a=t*t;c=c*u;c=fmaf(c,m[9],b);a=a*t;
    float value=fmaf(a,m[13],c);if(!isfinite(value))return false;*out=value;return true;
}
static bool bounded(const MwOriginalVisualLook *p)
{
    if(!p||!isfinite(p->black_intensity)||!isfinite(p->colour_intensity)||fabsf(p->black_intensity)>64||fabsf(p->colour_intensity)>64)return false;
    for(unsigned i=1;i<16;i+=4)if(!isfinite(p->black_curve[i])||!isfinite(p->colour_curve[i])||fabsf(p->black_curve[i])>64||fabsf(p->colour_curve[i])>64)return false;
    return true;
}
bool mw_original_visual_lookup(const MwOriginalVisualLook *p,bool black_off,bool colour_off,void *output,size_t bytes)
{
    if(!output||bytes!=MW_VISUAL_LOOK_BYTES||!bounded(p))return false;
    uintptr_t begin=(uintptr_t)output,source=(uintptr_t)p;
    if(begin>UINTPTR_MAX-bytes||source>UINTPTR_MAX-sizeof(*p)||
       (begin<source+sizeof(*p)&&source<begin+bytes))return false;
    float black[64],colour[64];
    for(unsigned i=0;i<64;i++){
        float b,c;if(!mw_original_visual_curve(p->black_curve,(float)i*(1.f/64.f),&b)||!mw_original_visual_curve(p->colour_curve,(float)i*(1.f/64.f),&c))return false;
        black[i]=b<=1.f?b:.999f;colour[i]=c<=1.f?c:.999f;
    }
    unsigned char *out=output;
    for(unsigned b=0;b<64;b++)for(unsigned c=0;c<64;c++){
        float x=fmaf(black[b],p->black_intensity,1.f-p->black_intensity)*255.f;
        float y=(colour[c]*p->colour_intensity)*127.f;
        unsigned at=(b*64+c)*4;out[at]=0;out[at+1]=black_off?0:(unsigned char)(int32_t)x;out[at+2]=colour_off?0:(unsigned char)(int32_t)y;out[at+3]=0;
    }
    return true;
}
bool mw_original_visual_constants(const MwOriginalVisualLook *p,MwOriginalVisualConstants *out)
{
    if(!p||!out||!isfinite(p->desaturation)||fabsf(p->desaturation)>64)return false;
    for(unsigned i=0;i<3;i++)if(!isfinite(p->colour_tint[i])||fabsf(p->colour_tint[i])>64)return false;
    MwOriginalVisualConstants v={{0},{0},{50,50,50,50}};
    unsigned char d=(unsigned char)(int32_t)(p->desaturation*255.f);for(unsigned i=0;i<4;i++)v.desaturation[i]=d;
    for(unsigned i=0;i<3;i++)v.tint[i]=(unsigned char)(int32_t)(p->colour_tint[i]*255.f);
    *out=v;return true;
}
static unsigned combine(unsigned a,unsigned b,unsigned factor,unsigned d,unsigned scale)
{
    /* GX regular ADD, zero bias: endpoint-expanded 8-bit interpolation,
       optional scale2 before rounding, followed by clamped register write. */
    unsigned weight=factor+(factor>>7);
    unsigned value=d+(((a*(256-weight)+b*weight)*scale+128)>>8);
    return value>255?255:value;
}
bool mw_original_visual_combine(const MwOriginalVisualConstants *k,const MwOriginalVisualTexels *t,unsigned char out[4])
{
    if(!k||!t||!out)return false;
    unsigned char result[4];
    unsigned alpha=combine(0,t->intensity[3],k->glow[3],0,2);
    for(unsigned c=0;c<3;c++){
        unsigned colour=combine(t->intensity[c],t->scene[c],k->desaturation[c],0,1);
        unsigned black=combine(0,colour,t->black_sample[c],0,1);
        unsigned bloom=combine(alpha,k->tint[c],t->colour_sample[c],black,1);
        result[c]=(unsigned char)combine(black,bloom,t->scene[c],0,1);
    }
    result[3]=(unsigned char)alpha;memcpy(out,result,sizeof(result));return true;
}
