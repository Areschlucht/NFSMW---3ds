#include "mw_race_knockout.h"
#include <math.h>
#include <string.h>
static int32_t signed_word(uint32_t v){int32_t s;memcpy(&s,&v,4);return s;}
static float f32(float v){volatile float x=v;return x;}
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool source_hash(const unsigned char *p,const char *s){
    for(unsigned i=0;i<32;i++){
        unsigned a=(unsigned char)s[i*2],b=(unsigned char)s[i*2+1];
        a=a>='a'?a-'a'+10:a-'0';b=b>='a'?b-'a'+10:b-'0';
        if(p[i]!=(a*16+b))return false;
    }return true;
}
bool mw_race_knockout_parameters(const MwRaceKnockoutPack *pack,uint32_t event,MwRaceKnockoutParameters *out){
    if(!pack||!pack->data||!out||!event)return false;
    size_t lo=0,hi=pack->count;
    while(lo<hi){size_t m=lo+(hi-lo)/2;uint32_t key=word(pack->data+128+m*80);if(key<event)lo=m+1;else hi=m;}
    if(lo==pack->count)return false;
    const unsigned char *r=pack->data+128+lo*80;if(word(r)!=event)return false;
    MwRaceKnockoutParameters p={.event=event,.laps=word(r+4),.knockouts_per_lap=word(r+8),.opponent_count=word(r+12)};
    for(unsigned i=0;i<15;i++)p.opponent_keys[i]=word(r+16+i*4);
    *out=p;return true;
}
bool mw_race_knockout_pack_open(MwRaceKnockoutPack *out,const void *data,size_t bytes){
    if(!out||!data||bytes<208||bytes>128+4096*80)return false;
    const unsigned char *p=data;uint32_t count=word(p+16);
    if(memcmp(p,"NKP1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||
       !count||count>4096||bytes!=128+(size_t)count*80||word(p+20)!=128)return false;
    for(unsigned i=24;i<64;i++)if(p[i])return false;
    if(!source_hash(p+64,"7ac98113d931cd90c68dbdb8e6ba94c643eef85a9af076a5f2e71ac4072d9ab6")||
       !source_hash(p+96,"33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166"))return false;
    uint32_t previous=0;
    for(uint32_t i=0;i<count;i++){
        const unsigned char *r=p+128+(size_t)i*80;uint32_t key=word(r),laps=word(r+4),k=word(r+8),n=word(r+12);
        if(!key||key<=previous||!laps||laps>INT32_MAX||!k||!n||n>=MW_RACE_KNOCKOUT_MAX_RACERS||k>n||word(r+76))return false;
        previous=key;
        for(unsigned j=0;j<15;j++)if((j<n&&!word(r+16+j*4))||(j>=n&&word(r+16+j*4)))return false;
    }
    *out=(MwRaceKnockoutPack){p,bytes,count};return true;
}
bool mw_race_knockout_plan(const MwRaceKnockoutInput *in,MwRaceKnockoutPlan *out){
    if(!in||!out||!in->roster_admitted||!in->racers||!in->racer_count||
       in->racer_count>MW_RACE_KNOCKOUT_MAX_RACERS)return false;
    MwRaceKnockoutPlan plan={0};
    if(in->original_type==3){
        plan.threshold=signed_word((uint32_t)in->opponents-
            (uint32_t)in->finished_lap*(uint32_t)in->knockouts_per_lap+1u);
        for(size_t i=0;i<in->racer_count;i++)
            if(in->racers[i].completed_laps>=in->finished_lap)plan.completed_count++;
        if((int32_t)plan.completed_count==plan.threshold){
            for(size_t i=0;i<in->racer_count;i++)
                if(!in->racers[i].knocked_out&&in->racers[i].completed_laps<in->finished_lap)
                    plan.racer_indices[plan.count++]=(uint32_t)i;
        }
    }
    *out=plan;return true;
}
bool mw_race_knockout_apply(MwRaceKnockoutRacer *state,const float now[3],bool *ranks){
    if(!state||!now||!ranks)return false;
    MwRaceKnockoutRacer next=*state;
    if(next.finished_racing){*ranks=false;return true;}
    for(unsigned i=0;i<3;i++){
        MwRaceKnockoutTimer *t=next.timers+i;
        if(!isfinite(now[i])||!isfinite(t->start_time)||!isfinite(t->total_time))return false;
        if(t->running)t->total_time=f32(t->total_time+f32(now[i]-t->start_time));
        if(!isfinite(t->total_time))return false;
        t->running=0;
    }
    next.knocked_out=true;*state=next;*ranks=true;return true;
}
