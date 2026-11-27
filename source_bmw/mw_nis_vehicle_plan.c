#include "mw_nis_vehicle_plan.h"
#include <string.h>
static uint32_t word(const unsigned char*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t crc(const unsigned char*p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool hash(const unsigned char *p,const char *hex){for(unsigned i=0;i<32;i++){unsigned v=0;for(unsigned j=0;j<2;j++){unsigned x=(unsigned char)*hex++;if(x>='0'&&x<='9')x-='0';else x=x-'a'+10;v=v*16+x;}if(p[i]!=v)return false;}return true;}
static bool model(const MwNisVehiclePlan *p,uint32_t offset){
    if(offset>=p->bytes-p->string_at)return false;
    const unsigned char *s=p->data+p->string_at+offset;size_t n=p->bytes-p->string_at-offset;
    for(unsigned i=0;i<48&&i<n;i++){if(!s[i])return i!=0;if(!((s[i]>='A'&&s[i]<='Z')||(s[i]>='0'&&s[i]<='9')||s[i]=='_'))return false;}return false;
}
bool mw_nis_vehicle_plan_open(MwNisVehiclePlan *out,const void *data,size_t bytes){
    const unsigned char *p=data;
    if(!out||!p||bytes<128||bytes>8192||memcmp(p,"NVB1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||
       !hash(p+32,"4164d8be4fd215d682b803202055abc10ffcb28a56942645e6554b3e7dac57fc")||
       !hash(p+64,"33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166")||
       !hash(p+96,"5b69c44ffcfc7013a3f24900b33617002b1f68f2484a9108daa5bfe5d72ad20c"))return false;
    MwNisVehiclePlan v={p,bytes,word(p+16),word(p+20),word(p+24),word(p+28)};
    if(v.scenes!=6||v.actors!=16||v.actor_at!=128+v.scenes*16||v.string_at!=v.actor_at+v.actors*16||v.string_at>=bytes||p[v.string_at])return false;
    unsigned used=0;
    for(unsigned i=0;i<v.scenes;i++){
        const unsigned char *r=p+128+i*16;uint32_t key=word(r),mode=word(r+4),first=word(r+8),count=word(r+12);
        if(!key||first!=used||count>8||count>v.actors-first||((mode==UINT32_MAX)?count!=0:(mode!=8&&mode!=9)||count!=8))return false;
        for(unsigned j=0;j<i;j++)if(word(p+128+j*16)==key)return false;
        used+=count;
    }
    if(used!=v.actors)return false;
    for(unsigned i=0;i<v.actors;i++){const unsigned char *r=p+v.actor_at+i*16;if(!word(r)||!word(r+4)||word(r+12)||!model(&v,word(r+8)))return false;}
    *out=v;return true;
}
static const unsigned char *scene(const MwNisVehiclePlan *p,uint32_t key){if(!p||!p->data)return NULL;for(unsigned i=0;i<p->scenes;i++){const unsigned char *r=p->data+128+i*16;if(word(r)==key)return r;}return NULL;}
bool mw_nis_vehicle_plan_scene(const MwNisVehiclePlan *p,uint32_t key,int32_t *mode,unsigned *count){const unsigned char *r=scene(p,key);if(!r||!mode||!count)return false;uint32_t raw=word(r+4);*mode=raw==UINT32_MAX?-1:(int32_t)raw;*count=word(r+12);return true;}
bool mw_nis_vehicle_plan_actor(const MwNisVehiclePlan *p,uint32_t key,unsigned slot,MwNisVehiclePlanActor *out){const unsigned char *r=scene(p,key);if(!r||!out||slot>=word(r+12))return false;r=p->data+p->actor_at+(word(r+8)+slot)*16;*out=(MwNisVehiclePlanActor){word(r),word(r+4),(const char*)p->data+p->string_at+word(r+8)};return true;}
