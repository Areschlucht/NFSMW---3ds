#include "mw_frontend_camera.h"
#include "mw_original_exp.h"
#include "mw_original_player_input.h"
#include <math.h>
#include <string.h>
enum { HEADER=192, COUNT=18, STRIDE=96, TOTAL=HEADER+COUNT*STRIDE };
static float f32(float v){volatile float r=v;return r;}
static uint32_t word(const unsigned char *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float number(const unsigned char *p){uint32_t w=word(p);float v;memcpy(&v,&w,4);return v;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool source(const unsigned char *p,const char *hex){
    for(unsigned i=0;i<32;i++){unsigned a=(unsigned char)hex[i*2],b=(unsigned char)hex[i*2+1];a=a>='a'?a-'a'+10:a-'0';b=b>='a'?b-'a'+10:b-'0';if(p[i]!=a*16+b)return false;}return true;
}
static bool data_valid(const float *p){
    for(unsigned i=0;i<8;i++)if(!isfinite(p[i]))return false;
    return fabsf(p[0])<=1440&&fabsf(p[1])<=1440&&p[2]>0&&p[2]<=10000&&fabsf(p[3])<=1440&&p[4]>1&&p[4]<179;
}
static bool record_valid(const MwFrontendCameraRecord *r){
    return r&&data_valid(r->data)&&isfinite(r->seconds)&&r->seconds>=0&&r->seconds<=60&&
        isfinite(r->damping)&&r->damping>=0&&r->damping<=100&&r->periods>=0&&r->periods<=32&&r->key;
}
static void decode(const unsigned char *p,MwFrontendCameraRecord *r){
    for(unsigned i=0;i<8;i++)r->data[i]=number(p+48+i*4);
    r->seconds=number(p+80);r->damping=number(p+84);r->periods=(int32_t)word(p+88);r->key=word(p+92);
}
bool mw_frontend_camera_open(MwFrontendCameraPack *out,const void *data,size_t bytes){
    if(!out||!data||bytes!=TOTAL)return false;
    const unsigned char *p=data;
    if(memcmp(p,"NFA1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||
       word(p+16)!=COUNT||word(p+20)!=HEADER||word(p+24)!=STRIDE)return false;
    for(unsigned i=28;i<40;i++)if(p[i])return false;
    static const char *const hashes[]={
        "33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166",
        "6ee16d55d92ad1b337a9b655989c32b2976f95e7c64e148cf83f482c613f79f7",
        "5b69c44ffcfc7013a3f24900b33617002b1f68f2484a9108daa5bfe5d72ad20c",
        "adbb364d58f348ee95d2b59e99d0312b1bd8079d77be7bc76bd40461ee2cc9c2"};
    for(unsigned i=0;i<4;i++)if(!source(p+40+i*32,hashes[i]))return false;
    for(unsigned i=168;i<HEADER;i++)if(p[i])return false;
    for(unsigned i=0;i<COUNT;i++){
        const unsigned char *r=p+HEADER+i*STRIDE;unsigned n=0;
        for(;n<48&&r[n];n++)if(!((r[n]>='a'&&r[n]<='z')||(r[n]>='0'&&r[n]<='9')||r[n]=='_'))return false;
        if(!n||n==48)return false;
        for(;n<48;n++)if(r[n])return false;
        MwFrontendCameraRecord v;decode(r,&v);if(!record_valid(&v))return false;
        for(unsigned j=0;j<i;j++){const unsigned char *s=p+HEADER+j*STRIDE;if(!strcmp((const char*)r,(const char*)s)||word(r+92)==word(s+92))return false;}
    }
    *out=(MwFrontendCameraPack){p,bytes};return true;
}
bool mw_frontend_camera_record(const MwFrontendCameraPack *p,const char *name,MwFrontendCameraRecord *out){
    if(!p||!p->data||p->bytes!=TOTAL||!name||!out)return false;
    for(unsigned i=0;i<COUNT;i++){
        const unsigned char *r=p->data+HEADER+i*STRIDE;
        if(!strcmp((const char*)r,name)){MwFrontendCameraRecord v;decode(r,&v);*out=v;return true;}
    }return false;
}
static bool state_valid(const MwFrontendCamera *s){
    return s&&s->initialized&&(s->mode==0||s->mode==2)&&data_valid(s->current)&&data_valid(s->start)&&data_valid(s->goal)&&
        isfinite(s->elapsed)&&s->elapsed>=0&&isfinite(s->duration)&&s->duration>=0&&s->duration<=60&&
        isfinite(s->damping)&&s->damping>=0&&s->damping<=100&&s->periods>=0&&s->periods<=32;
}
bool mw_frontend_camera_start(MwFrontendCamera *out,const MwFrontendCameraRecord *r){
    if(!out||!record_valid(r))return false;
    MwFrontendCamera s={.mode=2,.initialized=true,.damping=r->damping,.duration=r->seconds,.periods=r->periods};
    memcpy(s.current,r->data,sizeof(s.current));memcpy(s.start,r->data,sizeof(s.start));memcpy(s.goal,r->data,sizeof(s.goal));*out=s;return true;
}
/* Original80078cec: choose one adjacent revolution only, with strict ties.
 * A remainder/shortest-arc helper changes the tie and multi-turn behavior. */
static float best_angle(float start,float goal){
    float direct=fabsf(f32(start-goal)),plus=f32(goal+360),minus=f32(goal-360);
    float dp=fabsf(f32(start-plus)),dm=fabsf(f32(start-minus));
    if(dp<direct&&dp<dm)return plus;
    if(dm<direct&&dm<dp)return minus;
    return goal;
}
bool mw_frontend_camera_desire(MwFrontendCamera *state,const MwFrontendCameraRecord *r){
    if(!state_valid(state)||!record_valid(r))return false;
    MwFrontendCamera s=*state;
    memcpy(s.start,s.current,sizeof(s.start));memcpy(s.goal,r->data,sizeof(s.goal));
    const unsigned angles[]={0,1,3};for(unsigned i=0;i<3;i++){unsigned k=angles[i];s.goal[k]=best_angle(s.start[k],s.goal[k]);}
    s.elapsed=0;s.duration=r->seconds;s.damping=r->damping;s.periods=r->periods;s.mode=0;
    if(!state_valid(&s))return false;
    *state=s;return true;
}
bool mw_frontend_camera_step(MwFrontendCamera *state,float dt){
    if(!state_valid(state)||!isfinite(dt)||dt<0||dt>1)return false;
    if(state->mode==2)return true;
    MwFrontendCamera s=*state;s.elapsed=f32(s.elapsed+dt);float t=1;
    if(s.duration>0&&s.elapsed<s.duration)t=f32(s.elapsed/s.duration);
    float square=f32(t*t),decay,sine,cosine;
    if(!mw_original_exp(f32(-s.damping*square),&decay)||
       !mw_player_source_sincos(f32(f32(f32((float)s.periods+.5f)*square)*3.141592502593994f),&sine,&cosine))return false;
    float blend=f32(1-f32(decay*cosine)),remain=f32(1-blend);
    /* PPC fmadds for the five scalar channels; look-at instead copies the
     * difference vector, scales it, then adds the original start vector. */
    for(unsigned i=0;i<5;i++)s.current[i]=fmaf(remain,s.start[i],f32(blend*s.goal[i]));
    for(unsigned i=5;i<8;i++)s.current[i]=f32(s.start[i]+f32(f32(s.goal[i]-s.start[i])*blend));
    if(s.current[1]>360)s.current[1]=f32(s.current[1]-360);
    if(s.current[1]<0)s.current[1]=f32(s.current[1]+360);
    if(s.current[3]>360)s.current[3]=f32(s.current[3]-360);
    if(s.current[3]<0)s.current[3]=f32(s.current[3]+360);
    if(t>=1)s.mode=2;
    if(!state_valid(&s))return false;
    *state=s;return true;
}
