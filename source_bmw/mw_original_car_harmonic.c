#include "mw_original_car_harmonic.h"
#include "mw_gekko_math.h"
#include "mw_gekko_reciprocal.h"
#include <limits.h>
#include <math.h>
#include <string.h>
typedef MwCarHarmonicPair Pair;
#ifdef MW_CAR_HARMONIC_DIAGNOSTIC
float mw_car_harmonic_debug_pairs[64],mw_car_harmonic_debug_local[32];
#endif
static Pair pair(float a,float b){return (Pair){a,b};}
static Pair fill(float v){return pair(v,v);}
static Pair add(Pair a,Pair b){return pair(a.x+b.x,a.y+b.y);}
static Pair sub(Pair a,Pair b){return pair(a.x-b.x,a.y-b.y);}
static Pair mul(Pair a,Pair b){return pair(a.x*b.x,a.y*b.y);}
static Pair muls(Pair a,float b){return pair(a.x*b,a.y*b);}
static Pair madd(Pair a,Pair c,Pair b){return pair(fmaf(a.x,c.x,b.x),fmaf(a.y,c.y,b.y));}
static Pair madds(Pair a,float c,Pair b){return pair(fmaf(a.x,c,b.x),fmaf(a.y,c,b.y));}
static Pair select_pair(Pair a,Pair c,Pair b){return pair(a.x>=0?c.x:b.x,a.y>=0?c.y:b.y);}
static float from_bits(uint32_t bits){float v;memcpy(&v,&bits,4);return v;}
static uint32_t bits(float v){uint32_t b;memcpy(&b,&v,4);return b;}
static int32_t truncate_integer(float value)
{return !isfinite(value)||value<(-2147483648.f)||value>=2147483648.f?INT32_MIN:(int32_t)value;}
static Pair load(const float *p){return pair(p[0],p[1]);}
static void save(float *p,Pair v){p[0]=v.x;p[1]=v.y;}
static bool floats(const float *p,size_t n){for(size_t i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
void mw_car_harmonic_parameters(MwCarHarmonicParameters *p,bool in_game)
{
    if(p)*p=(MwCarHarmonicParameters){.alpha_min=0,.alpha_max=1,.light_scale=.800000011920928955078125f,
        .specular_scale=18,.specular_scale_ingame=1,.enabled_mask=15,.in_game=in_game};
}
bool mw_car_harmonic_prepare(MwCarHarmonicPrepared *out,const MwCarHarmonicMaterial *m,const MwCarHarmonicContext *c,const MwCarHarmonicParameters *parameters)
{
    if(!out||!m||!c||!parameters||c->type||!floats(m->cache,18)||!floats(c->colour,16)||!floats(c->direction,16)||!floats(c->eye,4)||
       !isfinite(parameters->alpha_min)||!isfinite(parameters->alpha_max)||!isfinite(parameters->light_scale)||
       !isfinite(parameters->specular_scale)||!isfinite(parameters->specular_scale_ingame)||(parameters->enabled_mask&~15u))return false;
    MwCarHarmonicPrepared t={.enabled_mask=parameters->enabled_mask,.in_game=parameters->in_game,.ready=true};
    Pair *p=t.pairs;float *s=t.local;const float *v=m->cache;
    s[2]=v[14];s[3]=v[16];save(s+4,load(v));save(s+6,load(v+4));
    p[18]=load(v+2);p[19]=load(v+6);save(s+8,load(v+8));save(s+10,load(v+10));
    save(s+12,load(v+11));save(s+14,load(v+13));save(s+16,load(v+14));
    if(parameters->hack_alpha){p[18].y=parameters->alpha_min;p[19].y=parameters->alpha_max-parameters->alpha_min;}
    save(s+20,load(c->eye));save(s+22,load(c->eye+2));
    p[20]=load(c->direction);p[21]=load(c->direction+4);p[22]=load(c->direction+8);
    p[14]=load(c->direction+2);save(s+24,load(c->direction+6));p[15]=load(c->direction+10);
    float scale=parameters->light_scale;
    if(parameters->in_game&&(m->key==0x93c0eaf6u||m->key==0xd3a9e9fau))scale*=.699999988079071044921875f;
    p[26]=muls(load(c->colour+10),scale);p[27]=muls(load(c->colour),scale);
    p[23]=muls(load(c->colour+4),scale);p[24]=muls(load(c->colour+8),scale);
    p[28]=muls(load(c->colour+2),scale);p[25]=muls(load(c->colour+6),scale);p[29]=sub(p[26],p[26]);
    s[27]=parameters->specular_scale_ingame;s[28]=parameters->specular_scale;
    for(unsigned i=0;i<32;i++)if(!isfinite(t.pairs[i].x)||!isfinite(t.pairs[i].y))return false;
    if(!floats(t.local,32))return false;
    *out=t;return true;
}
static bool quantize(Pair v,uint8_t out[2])
{
    if(!isfinite(v.x)||!isfinite(v.y))return false;
    float a[2]={v.x*128.f,v.y*128.f};
    for(unsigned i=0;i<2;i++)out[i]=a[i]<0?0:a[i]>255?255:(uint8_t)a[i];
    return true;
}
bool mw_car_harmonic_vertex(const MwCarHarmonicPrepared *prepared,const MwCarHarmonicVertex *vertex,MwCarHarmonicChannels *out)
{
    if(!prepared||!prepared->ready||!vertex||!out)return false;
    Pair p[32];float s[32];memcpy(p,prepared->pairs,sizeof(p));memcpy(s,prepared->local,sizeof(s));
    const Pair l1={.666666686534881591796875f,.666666686534881591796875f};
    const Pair l2={.4000000059604644775390625f,.4000000059604644775390625f};
    const Pair l3={.2857142984867095947265625f,.2857142984867095947265625f};
    const Pair e1={.24999868869781494140625f,.24999868869781494140625f};
    const Pair e2={.03125758469104766845703125f,.03125758469104766845703125f};
    const Pair e3={.00259137130342423915863037109375f,.00259137130342423915863037109375f};
    p[13]=pair(vertex->position[0]/2048.f,vertex->position[1]/2048.f);p[12]=pair(vertex->position[2]/2048.f,1);
    p[6]=pair(vertex->normal[0]/64.f,vertex->normal[1]/64.f);p[5]=pair(vertex->normal[2]/64.f,1);
    p[0]=load(s+20);p[11]=load(s+22);p[13]=sub(p[0],p[13]);p[4]=l2;
    p[0]=mul(p[13],p[13]);p[7]=l1;p[12]=sub(p[11],p[12]);p[1]=fill(1);
    p[0]=pair(p[0].x+p[0].y,p[0].y);p[0]=madds(p[12],p[12].x,p[0]);p[3]=e1;
    p[0]=pair((float)mw_gekko_frsqrte(p[0].x),(float)mw_gekko_frsqrte(p[0].y));
    p[13]=muls(p[13],p[0].x);p[2]=e2;p[10]=mul(p[13],p[6]);p[8]=l3;
    p[12]=muls(p[12],p[0].x);p[31]=fill(0);p[9]=e3;
    p[10]=pair(p[10].x+p[10].y,p[10].y);p[10]=madds(p[12],p[5].x,p[10]);
    p[0]=muls(p[6],p[10].x);p[0]=add(p[0],p[0]);p[0]=sub(p[0],p[13]);
    p[11]=muls(p[5],p[10].x);p[13]=muls(p[0],p[20].x);p[11]=add(p[11],p[11]);
    p[0]=madds(p[0],p[21].x,p[13]);p[11]=sub(p[11],p[12]);p[11]=madds(p[11],p[22].x,p[0]);
    p[11]=select_pair(p[11],p[11],p[29]);p[0]=mul(p[11],p[11]);p[11]=mul(p[11],p[0]);
    p[11]=mul(p[11],p[11]);p[0]=fill(p[11].y);
    p[13]=fill(p[0].x-.00999999977648258209228515625f);p[13].x=p[13].x>=0?p[0].x:.00999999977648258209228515625f;
    p[10]=fill(p[10].x);p[0]=fill(p[0].x-1);p[13].x=p[0].x>=0?1:p[13].x;
    p[10]=select_pair(p[10],p[10],p[29]);float scratch=p[13].x;
    p[12]=fill(p[10].x);p[7]=mul(p[7],p[12]);p[13]=mul(p[12],p[12]);
    p[4]=madd(p[4],p[13],p[7]);p[7]=fill(s[2]);p[13]=mul(p[13],p[12]);
    p[12]=fill(s[3]);p[8]=madd(p[8],p[13],p[4]);p[0].x=(float)(int32_t)bits(scratch);
    p[4]=load(s+16);p[8]=mul(p[8],p[4]);p[3]=madd(p[3],p[8],p[1]);p[13]=mul(p[8],p[8]);
    p[2]=madd(p[2],p[13],p[3]);p[4]=load(s+24);p[0]=fill(p[0].x);
    p[0]=fill(fmaf(p[0].x,p[7].x,p[12].x));p[13]=mul(p[13],p[8]);p[12].x=p[0].x;
    p[9]=madd(p[9],p[13],p[2]);int32_t integer=truncate_integer(p[12].x);p[9]=mul(p[9],p[9]);
    p[13]=muls(p[20],p[6].x);p[0]=muls(p[14],p[6].x);p[9]=mul(p[9],p[9]);
    p[7]=fill(from_bits((uint32_t)integer));p[13]=madds(p[21],p[6].y,p[13]);
    p[6]=madds(p[4],p[6].y,p[0]);p[4]=load(s+10);
    p[9]=pair(mw_gekko_reciprocal_estimate(p[9].x),mw_gekko_reciprocal_estimate(p[9].y));
    p[0]=sub(p[9],p[31]);p[0]=select_pair(p[0],p[9],p[31]);
    p[8]=fill(p[7].x-.00999999977648258209228515625f);p[8].x=p[8].x>=0?p[7].x:.00999999977648258209228515625f;
    p[9]=sub(p[9],p[1]);p[9]=select_pair(p[9],p[1],p[0]);p[7]=fill(p[7].x-1);
    p[0]=load(s+14);p[12]=fill(p[9].x);p[8].x=p[7].x>=0?1:p[8].x;
    p[7]=madds(p[0],p[12].x,p[4]);p[0]=fill(.5f);p[13]=madds(p[22],p[5].x,p[13]);
    p[4]=load(s+12);p[13]=select_pair(p[13],p[13],p[29]);p[8]=fill(p[8].x*p[0].x);s[31]=p[8].x;
    p[2]=muls(p[28],p[13].x);p[8]=load(s+8);p[3]=muls(p[27],p[13].x);
    p[2]=madds(p[25],p[13].y,p[2]);p[3]=madds(p[23],p[13].y,p[3]);p[13]=fill(s[31]);
    p[12]=madds(p[4],p[12].x,p[8]);p[8]=load(s+4);p[5]=madds(p[15],p[5].x,p[6]);
    p[0]=p[13];p[5]=select_pair(p[5],p[5],p[29]);p[7]=muls(p[7],p[0].x);p[12]=muls(p[12],p[0].x);
    p[0]=load(s+6);p[6]=madds(p[19],p[10].x,p[18]);p[2]=madds(p[26],p[5].x,p[2]);
    p[4]=muls(p[28],p[11].x);p[10]=madds(p[0],p[10].x,p[8]);p[3]=madds(p[24],p[5].x,p[3]);
    p[2]=mul(p[2],p[6]);p[11]=muls(p[27],p[11].x);p[9]=fill(p[9].y);p[9]=fill(p[9].x+p[9].x);
    p[3]=mul(p[3],p[10]);s[30]=p[9].x;p[2]=pair(p[2].x,p[6].y);p[11]=mul(p[11],p[12]);p[4]=mul(p[4],p[7]);
    p[7]=fill(prepared->in_game?s[27]:s[28]);p[8]=fill(s[30]);p[0]=p[7];
    p[4]=muls(p[4],p[0].x);p[11]=muls(p[11],p[0].x);p[4]=pair(p[4].x,p[8].x);
    MwCarHarmonicChannels result;
#ifdef MW_CAR_HARMONIC_DIAGNOSTIC
    memcpy(mw_car_harmonic_debug_pairs,p,sizeof(p));memcpy(mw_car_harmonic_debug_local,s,sizeof(s));
#endif
    if(!quantize(p[3],result.colour0)||!quantize(p[2],result.colour0+2)||!quantize(p[11],result.colour1)||!quantize(p[4],result.colour1+2))return false;
    if(!(prepared->enabled_mask&1))memset(result.colour0,0,3);
    if(!(prepared->enabled_mask&2))result.colour0[3]=0;
    if(!(prepared->enabled_mask&4))memset(result.colour1,0,3);
    if(!(prepared->enabled_mask&8))result.colour1[3]=0;
    result.colour0[0]|=1;*out=result;return true;
}
