#include "mw_ai_race_potentials.h"
#include <math.h>
#include <string.h>
static float f32(float v){volatile float r=v;return r;}
static bool finite_values(const float *p,size_t n){for(size_t i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
static float max(float a,float b){return a>b?a:b;}
static float min(float a,float b){return a<b?a:b;}
static float bias(float skill,float performance){float span=f32(1-performance);if(span<=9.999999974752427e-7f)return 0;return min(max(f32(f32(skill-performance)/span),0),1);}
static bool vehicle_valid(const MwAIRacePotentialVehicle *v){
    if(!finite_values(&v->nos_boost,2))return false;
    if(v->performance_present&&!finite_values(v->performance,3))return false;
    if(v->ai_present&&(!finite_values(&v->mass,6)||v->mass<=0||v->gravity==0))return false;
    return true;
}
static void grip(const MwAIRacePotentialVehicle *v,float out[2]){
    out[0]=out[1]=0;if(!v->ai_present)return;
    out[0]=min(v->static_grip[0],v->static_grip[1]);
    /* Original Physics::Info::AerodynamicDownforce80223ADC is linear in its
       supplied top speed: ((speed+speed)*AERO_COEFFICIENT)*1000. */
    float downforce=f32(f32(f32(v->top_speed+v->top_speed)*v->aero_coefficient)*1000);
    float load=f32(f32(-downforce/v->mass)+v->gravity);
    out[1]=f32(f32(out[0]*load)/v->gravity);
}
bool mw_ai_race_compute_potentials(const MwAIRacePotentialsInput *in,MwAIRacePotentials *state){
    if(!in||!state||in->player_count>MW_AI_POTENTIAL_PLAYERS_MAX||
       (in->player_count&&!in->players)||!vehicle_valid(&in->owner)||!finite_values(state->performance_bias,3))return false;
    for(size_t i=0;i<in->player_count;i++)if(!vehicle_valid(in->players+i))return false;
    MwAIRacePotentials s=*state;
    if(in->manager_present&&in->event_present&&in->manager_mode==2){
        float skill=in->perpetrator_racer_present&&in->perpetrator_attrib_present?in->event_skill:0;
        if(!isfinite(skill))return false;
        float performance[3]={0};bool found=false;
        for(size_t i=0;i<in->player_count;i++)if(in->players[i].performance_present){
            for(unsigned j=0;j<3;j++)performance[j]=max(performance[j],in->players[i].performance[j]);
            found=true;
        }
        if(found)for(unsigned j=0;j<3;j++)s.performance_bias[j]=bias(skill,performance[j]);
    }else memset(s.performance_bias,0,sizeof s.performance_bias);
    float own_grip[2],limited_grip[2];grip(&in->owner,own_grip);memcpy(limited_grip,own_grip,sizeof own_grip);
    float own_boost=max(f32(in->owner.nos_boost-1),0),boost=own_boost,capacity=in->owner.nos_capacity;
    float own_top=in->owner.ai_present?in->owner.top_speed:0,top=own_top;
    for(size_t i=0;i<in->player_count;i++){
        const MwAIRacePotentialVehicle *p=in->players+i;float g[2];grip(p,g);
        if(p->ai_present)for(unsigned j=0;j<2;j++)limited_grip[j]=min(limited_grip[j],g[j]);
        boost=min(boost,max(f32(p->nos_boost-1),0));capacity=min(capacity,p->nos_capacity);
        float speed=p->ai_present?p->top_speed:0;if(speed>0)top=min(top,speed);
    }
    s.start_grip=fmaf(f32(own_grip[0]-limited_grip[0]),s.performance_bias[1],limited_grip[0]);
    s.end_grip=fmaf(f32(own_grip[1]-limited_grip[1]),s.performance_bias[1],limited_grip[1]);
    s.nos_capability=fmaf(f32(own_boost-boost),s.performance_bias[2],boost);
    if(in->pursuit||in->flee){s.usable_nos=1;s.bottle_time=in->owner.nos_capacity;}
    else if(in->owner.nos_capacity>9.999999974752427e-7f&&s.nos_capability>0){
        float factor=f32(s.nos_capability/own_boost);
        s.usable_nos=f32(f32(capacity/in->owner.nos_capacity)*factor);s.bottle_time=in->owner.nos_capacity;
    }else s.usable_nos=s.bottle_time=0;
    s.top_speed=fmaf(f32(own_top-top),s.performance_bias[0],top);
    if(!finite_values(s.performance_bias,9))return false;
    *state=s;return true;
}
static uint32_t word(const unsigned char *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char *p){uint32_t b=word(p);float v;memcpy(&v,&b,4);return v;}
static uint32_t crc(const unsigned char*p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool source_hash(const unsigned char*p,const char*s){for(unsigned i=0;i<32;i++){unsigned a=(unsigned char)s[2*i],b=(unsigned char)s[2*i+1];a=a>='a'?a-'a'+10:a-'0';b=b>='a'?b-'a'+10:b-'0';if(p[i]!=(a*16+b))return false;}return true;}
bool mw_ai_race_potential_pack_open(MwAIRacePotentialPack *out,const void *data,size_t bytes){
    if(!out||!data||bytes<224||bytes>65536)return false;
    const unsigned char *p=data;uint32_t n=word(p+16),skills=word(p+28);
    bool legacy=!memcmp(p,"NAP1",4)&&word(p+4)==1;
    bool extended=!memcmp(p,"NAP2",4)&&word(p+4)==2;
    if((!legacy&&!extended)||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||
       !n||n>256||skills>4096||(legacy&&skills)||bytes!=128+n*96+skills*8||word(p+20)!=128||word(p+24)!=96||
       !source_hash(p+32,"5b69c44ffcfc7013a3f24900b33617002b1f68f2484a9108daa5bfe5d72ad20c")||
       !source_hash(p+64,"33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166"))return false;
    if(legacy){for(unsigned i=96;i<128;i++)if(p[i])return false;}
    else if(!source_hash(p+96,"7ac98113d931cd90c68dbdb8e6ba94c643eef85a9af076a5f2e71ac4072d9ab6"))return false;
    for(unsigned i=0;i<n;i++){
        const unsigned char *r=p+128+i*96;
        if(!word(r)||word(r+4)>1||word(r+92)||real(r+20)<=0||real(r+36)==0)return false;
        for(unsigned j=8;j<92;j+=4)if(!isfinite(real(r+j)))return false;
        for(unsigned j=0;j<i;j++)if(word(p+128+j*96)==word(r))return false;
    }
    for(unsigned i=0;i<skills;i++){
        const unsigned char *r=p+128+n*96+i*8;
        if(!word(r)||!isfinite(real(r+4)))return false;
        for(unsigned j=0;j<i;j++)if(word(p+128+n*96+j*8)==word(r))return false;
    }
    *out=(MwAIRacePotentialPack){p,bytes,n,skills};return true;
}
bool mw_ai_race_potential_skill(const MwAIRacePotentialPack *p,uint32_t key,float *out){
    if(!p||!p->data||!out)return false;
    for(unsigned i=0;i<p->skills;i++){
        const unsigned char *r=p->data+128+p->count*96+i*8;
        if(word(r)==key){*out=real(r+4);return true;}
    }
    return false;
}
bool mw_ai_race_potential_stock(const MwAIRacePotentialPack *p,uint32_t key,
    MwAIRacePotentialVehicle *out,float table[10],bool *valid){
    if(!p||!p->data||!out)return false;
    for(unsigned i=0;i<p->count;i++){
        const unsigned char *r=p->data+128+i*96;if(word(r)!=key)continue;
        MwAIRacePotentialVehicle v={.ai_present=true,.performance_present=true,
            .mass=real(r+20),.static_grip={real(r+24),real(r+28)},
            .aero_coefficient=real(r+32),.gravity=real(r+36),.top_speed=real(r+40),
            .nos_boost=real(r+44),.nos_capacity=real(r+48)};
        for(unsigned j=0;j<3;j++)v.performance[j]=real(r+8+j*4);
        if(table)for(unsigned j=0;j<10;j++)table[j]=real(r+52+j*4);
        if(valid)*valid=word(r+4)!=0;
        *out=v;return true;
    }
    return false;
}
