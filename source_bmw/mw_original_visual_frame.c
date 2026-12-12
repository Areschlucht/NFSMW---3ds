#include "mw_original_visual_frame.h"
#include <limits.h>
#include <string.h>
static bool extent(const void *p,size_t stride,unsigned width,unsigned height,unsigned channels,size_t *bytes)
{
    if(!p||!width||!height||width>2048||height>2048||stride<(size_t)width*channels||stride>SIZE_MAX/height)return false;
    *bytes=(height-1)*stride+(size_t)width*channels;
    return (uintptr_t)p<=UINTPTR_MAX-*bytes;
}
static bool overlap(const void *a,size_t na,const void *b,size_t nb)
{return (uintptr_t)a<(uintptr_t)b+nb&&(uintptr_t)b<(uintptr_t)a+na;}
bool mw_original_visual_intensity_copy(const unsigned char *rgba,size_t stride,unsigned w,unsigned h,bool aa,bool rounded,unsigned char *out,size_t outstride)
{
    size_t input_bytes,output_bytes;
    if(aa||!extent(rgba,stride,w,h,4,&input_bytes)||!extent(out,outstride,w,h,1,&output_bytes)||overlap(rgba,input_bytes,out,output_bytes))return false;
    for(unsigned y=0;y<h;y++){
        const unsigned char *prev=rgba+(y?y-1:0)*stride,*row=rgba+y*stride,*next=rgba+(y+1<h?y+1:y)*stride;
        for(unsigned x=0;x<w;x++){
            unsigned rgb[3];for(unsigned c=0;c<3;c++)rgb[c]=(prev[x*4+c]*12u+row[x*4+c]*26u+next[x*4+c]*12u)>>6;
            unsigned value=4096+66*rgb[0]+129*rgb[1]+25*rgb[2]+(rounded?128u:0u);
            out[y*outstride+x]=(unsigned char)(value>>8);
        }
    }
    return true;
}
static unsigned wrap(int v,MwOriginalVisualWrap mode)
{
    if(mode==MW_VISUAL_CLAMP)return v<0?0:v>63?63:(unsigned)v;
    if(mode==MW_VISUAL_REPEAT)return (unsigned)v&63u;
    unsigned mirrored=(unsigned)v&127u;return mirrored<64?mirrored:127-mirrored;
}
static unsigned table_value(const unsigned char *table,int s,int t,unsigned channel,const MwOriginalVisualSampler *sampler)
{return table[(wrap(t,sampler->wrap_t)*64+wrap(s,sampler->wrap_s))*4+channel];}
static unsigned sample(const unsigned char *table,int s,int t,unsigned channel,const MwOriginalVisualSampler *sampler)
{
    if(!sampler->linear)return table_value(table,s/128,t/128,channel,sampler);
    s-=64;t-=64;
    /* Explicit floor keeps negative half-texel coordinates portable in C. */
    int sx=s<0?-((127-s)/128):s/128,ty=t<0?-((127-t)/128):t/128;
    unsigned fx=(unsigned)(s-sx*128),fy=(unsigned)(t-ty*128);
    unsigned result=table_value(table,sx,ty,channel,sampler)*(128-fx)*(128-fy)+
        table_value(table,sx+1,ty,channel,sampler)*fx*(128-fy)+
        table_value(table,sx,ty+1,channel,sampler)*(128-fx)*fy+
        table_value(table,sx+1,ty+1,channel,sampler)*fx*fy;
    return result>>14;
}
bool mw_original_visual_response(const void *table,size_t bytes,const MwOriginalVisualSampler *sampler,unsigned char black[256],unsigned char colour[256])
{
    if(!table||bytes!=MW_VISUAL_LOOK_BYTES||!sampler||!black||!colour||
       (unsigned)sampler->wrap_s>MW_VISUAL_MIRROR||(unsigned)sampler->wrap_t>MW_VISUAL_MIRROR)return false;
    if((uintptr_t)table>UINTPTR_MAX-bytes||(uintptr_t)black>UINTPTR_MAX-256||(uintptr_t)colour>UINTPTR_MAX-256||
       (uintptr_t)sampler>UINTPTR_MAX-sizeof(*sampler))return false;
    if(overlap(table,bytes,black,256)||overlap(table,bytes,colour,256)||overlap(black,256,colour,256)||
       overlap(sampler,sizeof(*sampler),black,256)||overlap(sampler,sizeof(*sampler),colour,256))return false;
    for(unsigned i=0;i<256;i++){
        int black_t=(int)(((204*i)>>3)<<1),colour_s=(int)(((102*i)>>3)<<1);
        black[i]=(unsigned char)sample(table,0,black_t,1,sampler);
        colour[i]=(unsigned char)sample(table,colour_s,0,2,sampler);
    }
    return true;
}
bool mw_original_visual_frame(const MwOriginalVisualConstants *k,const unsigned char *rgba,size_t stride,const unsigned char *intensity,size_t istride,unsigned w,unsigned h,const unsigned char black[256],const unsigned char colour[256],unsigned char *out,size_t outstride)
{
    size_t input_bytes,intensity_bytes,output_bytes;
    if(!k||!black||!colour||!extent(rgba,stride,w,h,4,&input_bytes)||!extent(intensity,istride,w,h,1,&intensity_bytes)||!extent(out,outstride,w,h,4,&output_bytes))return false;
    if((out!=rgba||outstride!=stride)&&overlap(rgba,input_bytes,out,output_bytes))return false;
    if(overlap(intensity,intensity_bytes,out,output_bytes)||overlap(black,256,out,output_bytes)||overlap(colour,256,out,output_bytes)||overlap(k,sizeof(*k),out,output_bytes))return false;
    for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
        unsigned value=intensity[y*istride+x];MwOriginalVisualTexels t;
        memcpy(t.scene,rgba+y*stride+x*4,4);memset(t.intensity,(int)value,4);memset(t.black_sample,black[value],4);memset(t.colour_sample,colour[value],4);
        unsigned char pixel[4];(void)mw_original_visual_combine(k,&t,pixel);memcpy(out+y*outstride+x*4,pixel,4);
    }
    return true;
}
