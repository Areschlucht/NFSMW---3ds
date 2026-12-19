#include "mw_career_garage.h"
#include <stdlib.h>
#include <string.h>
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint64_t wide(const unsigned char *p){return (uint64_t)word(p)|((uint64_t)word(p+4)<<32);}
static void put(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static void putwide(unsigned char *p,uint64_t v){put(p,(uint32_t)v);put(p+4,(uint32_t)(v>>32));}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool sources(const MwCareerGarageSources *p){return p&&p->opening&&p->opening->data&&p->vehicles&&p->vehicles->data&&p->rewards&&p->rewards->data;}
static bool zero(const void *data,size_t n){const unsigned char *p=data;while(n--)if(*p++)return false;return true;}
static bool car_equal(const MwCareerRewardCar *a,const MwCareerRewardCar *b){return !memcmp(a->model,b->model,32)&&!memcmp(a->preset,b->preset,32)&&a->frontend_key==b->frontend_key&&a->vehicle_key==b->vehicle_key&&a->filter_bits==b->filter_bits&&a->physics_level==b->physics_level&&!memcmp(a->parts,b->parts,sizeof(a->parts))&&!memcmp(a->upgrade_levels,b->upgrade_levels,sizeof(a->upgrade_levels));}
static bool factory(MwCareerGarageCar *out,const MwCareerGarageSources *p,uint32_t key){
    if(!out||!sources(p)||!key)return false;
    MwCareerCar choice={0};bool found=false;
    for(unsigned i=0;i<MW_CAREER_CARS;i++){MwCareerCar c;if(!mw_career_car(p->opening,i,&c))return false;if(c.key==key){choice=c;found=true;break;}}
    MwVehicleSpec spec;if(!found||!mw_vehicle_catalog_find_frontend(p->vehicles,key,&spec)||!spec.player_usable)return false;
    char model[32]={0};unsigned n=0;
    for(;choice.model[n]&&n<31;n++){
        unsigned char c=(unsigned char)choice.model[n];if(c>='a'&&c<='z')c=(unsigned char)(c-'a'+'A');
        if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))return false;
        model[n]=(char)c;
    }
    if(!n||choice.model[n]||strcmp(model,spec.id))return false;
    MwCareerGarageCar car={.kind=MW_GARAGE_FACTORY,.filter_bits=0x000f0002,.frontend_key=key,.ecar_key=spec.ecar_key,.purchase_cost=choice.cost};
    memcpy(car.car.model,model,sizeof(model));car.car.frontend_key=key;car.car.vehicle_key=key;
    *out=car;return true;
}
static bool reward_bin(const MwCareerRewardsPack *p,uint32_t event,unsigned *bin){
    for(unsigned i=2;i<=15;i++){uint32_t key;if(!mw_career_rewards_event(p,i,&key))return false;if(key==event){*bin=i;return true;}}return false;
}
static bool preset(MwCareerGarageCar *out,const MwCareerGarageSources *p,const MwCareerRewardCommand *c){
    unsigned bin;if(!out||!sources(p)||!c||!c->alias_id||c->effect!=MW_REWARD_EFFECT_CAR||c->type!=18||c->slot>=3||
       c->create_filter_bits!=0x000f0002||c->owned_filter_or!=0x40||!reward_bin(p->rewards,c->event,&bin))return false;
    MwCareerRewardCar original;if(!mw_career_rewards_car(p->rewards,bin,&original)||!car_equal(&original,&c->car)||original.frontend_key>UINT32_MAX||original.vehicle_key>UINT32_MAX)return false;
    MwCareerRewardInventory empty[63]={0};MwCareerRewardState offer;
    if(!mw_career_rewards_prepare(&offer,p->rewards,c->alias_id,bin,c->event,true,1,2,0,empty))return false;
    bool matching=false;for(unsigned i=0;i<6;i++)if(offer.cards[i].type==18&&offer.cards[i].source_key==c->source_key&&offer.cards[i].value==c->value)matching=true;
    MwVehicleSpec spec;if(!matching||!mw_vehicle_catalog_find_id(p->vehicles,original.model,&spec)||!spec.player_usable||spec.frontend_key!=(uint32_t)original.frontend_key)return false;
    *out=(MwCareerGarageCar){.kind=MW_GARAGE_RIVAL_PRESET,.filter_bits=c->create_filter_bits|c->owned_filter_or,.frontend_key=spec.frontend_key,.ecar_key=spec.ecar_key,.reward_event=c->event,.reward_slot=c->slot,.preset_handle=c->value,.car=original};return true;
}
bool mw_career_garage_start(MwCareerGarage *out,const MwCareerGarageSources *p,const MwCareer *opening){
    if(!out||!sources(p)||!opening||!opening->alias_id||opening->phase!=MW_CAREER_FREE_ROAM||opening->step!=MW_CAREER_STAGES||!opening->cash_known||!opening->owned_car||opening->selected_car!=opening->owned_car)return false;
    MwCareerGarageCar first;if(!factory(&first,p,opening->owned_car))return false;
    memset(out,0,sizeof(*out));out->alias_id=opening->alias_id;out->count=1;out->selected=0;out->first_frontend_key=opening->owned_car;out->cars[0]=first;return true;
}
bool mw_career_garage_get(const MwCareerGarage *g,uint32_t handle,MwCareerGarageCar *out){
    if(!g||!g->alias_id||!out||handle>=25||g->cars[handle].kind==MW_GARAGE_EMPTY)return false;
    *out=g->cars[handle];return true;
}
bool mw_career_garage_nth(const MwCareerGarage *g,unsigned index,uint32_t *handle,MwCareerGarageCar *out){
    if(!g||!g->alias_id||!handle||!out||index>=g->count)return false;
    unsigned n=0;for(unsigned i=0;i<25;i++)if(g->cars[i].kind!=MW_GARAGE_EMPTY){if(n++==index){*handle=i;*out=g->cars[i];return true;}}return false;
}
bool mw_career_garage_select(MwCareerGarage *g,uint32_t handle){
    if(!g||!g->alias_id||handle>=25||g->impound[handle].strikes>=MW_IMPOUND_LIMIT||g->cars[handle].kind==MW_GARAGE_EMPTY||!(g->cars[handle].filter_bits&2))return false;
    g->selected=handle;return true;
}
bool mw_career_garage_valid(const MwCareerGarage *g,const MwCareerGarageSources *p){
    if(!g||!sources(p)||!g->alias_id||g->count<1||g->count>25||g->selected>=25||g->cars[g->selected].kind==MW_GARAGE_EMPTY||g->cars[0].kind!=MW_GARAGE_FACTORY||g->cars[0].frontend_key!=g->first_frontend_key)return false;
    unsigned count=0;
    for(unsigned i=0;i<25;i++){
        const MwCareerGarageCar *c=g->cars+i;
        MwImpound status=g->impound[i];
        if(status.strikes>MW_IMPOUND_LIMIT||status.wait>MW_IMPOUND_WAIT||status.evades>2||
           (status.strikes==MW_IMPOUND_LIMIT?status.evades!=0:status.wait!=0))return false;
        if(c->kind==MW_GARAGE_EMPTY){
            if(status.strikes||status.evades)return false;
            if(c->filter_bits||c->frontend_key||c->ecar_key||c->purchase_cost||c->reward_event||c->reward_slot||c->preset_handle||!zero(c->car.model,32)||!zero(c->car.preset,32)||c->car.frontend_key||c->car.vehicle_key||c->car.filter_bits||c->car.physics_level||!zero(c->car.parts,sizeof(c->car.parts))||!zero(c->car.upgrade_levels,sizeof(c->car.upgrade_levels)))return false;
            continue;
        }
        count++;
        if(c->kind==MW_GARAGE_FACTORY){
            MwCareerGarageCar expected;if(!factory(&expected,p,c->frontend_key)||c->filter_bits!=expected.filter_bits||c->ecar_key!=expected.ecar_key||c->purchase_cost!=expected.purchase_cost||c->reward_event||c->reward_slot||c->preset_handle||!car_equal(&c->car,&expected.car))return false;
        }else if(c->kind==MW_GARAGE_RIVAL_PRESET){
            unsigned bin;MwCareerRewardCar original;MwVehicleSpec spec;
            if(!c->reward_event||c->reward_slot>=3||c->purchase_cost||c->filter_bits!=0x000f0042||!reward_bin(p->rewards,c->reward_event,&bin)||!mw_career_rewards_car(p->rewards,bin,&original)||!car_equal(&c->car,&original)||original.frontend_key>UINT32_MAX||c->frontend_key!=(uint32_t)original.frontend_key||!mw_vehicle_catalog_find_id(p->vehicles,c->car.model,&spec)||!spec.player_usable||spec.frontend_key!=c->frontend_key||spec.ecar_key!=c->ecar_key)return false;
            MwCareerRewardInventory empty[63]={0};MwCareerRewardState offer;
            if(!mw_career_rewards_prepare(&offer,p->rewards,g->alias_id,bin,c->reward_event,true,1,2,0,empty))return false;
            bool pink=false;for(unsigned j=0;j<6;j++)if(offer.cards[j].type==18&&offer.cards[j].value==c->preset_handle)pink=true;
            if(!pink)return false;
            for(unsigned j=0;j<i;j++)if(g->cars[j].kind==MW_GARAGE_RIVAL_PRESET&&g->cars[j].reward_event==c->reward_event)return false;
        }else return false;
    }return count==g->count;
}
bool mw_career_garage_add_reward(MwCareerGarage *g,const MwCareerGarageSources *p,const MwCareerRewardCommand *command,uint32_t *handle){
    if(!handle||!g||!command||g->alias_id!=command->alias_id||!mw_career_garage_valid(g,p))return false;
    MwCareerGarageCar car;if(!preset(&car,p,command))return false;
    unsigned free_slot=25;
    for(unsigned i=0;i<25;i++){
        if(g->cars[i].kind==MW_GARAGE_EMPTY&&free_slot==25)free_slot=i;
        if(g->cars[i].kind==MW_GARAGE_RIVAL_PRESET&&g->cars[i].reward_event==command->event){
            const MwCareerGarageCar *old=g->cars+i;
            if(old->reward_slot!=command->slot||old->preset_handle!=command->value||!car_equal(&old->car,&car.car))return false;
            *handle=i;return true;
        }
    }
    if(free_slot>=25||g->count>=25)return false;
    g->cars[free_slot]=car;g->count++;*handle=free_slot;return true;
}
static void encode_car(unsigned char *p,const MwCareerGarageCar *c){
    uint32_t fields[]={(uint32_t)c->kind,c->filter_bits,c->frontend_key,c->ecar_key,c->purchase_cost,c->reward_event,c->reward_slot,c->preset_handle};
    for(unsigned i=0;i<8;i++)put(p+i*4,fields[i]);
    memcpy(p+32,c->car.model,32);memcpy(p+64,c->car.preset,32);putwide(p+96,c->car.frontend_key);putwide(p+104,c->car.vehicle_key);put(p+112,c->car.filter_bits);put(p+116,c->car.physics_level);
    for(unsigned i=0;i<139;i++)put(p+120+i*4,c->car.parts[i]);
    for(unsigned i=0;i<7;i++)put(p+676+i*4,c->car.upgrade_levels[i]);
}
static MwCareerGarageCar decode_car(const unsigned char *p){
    MwCareerGarageCar c={.kind=(MwCareerGarageKind)word(p),.filter_bits=word(p+4),.frontend_key=word(p+8),.ecar_key=word(p+12),.purchase_cost=word(p+16),.reward_event=word(p+20),.reward_slot=word(p+24),.preset_handle=word(p+28)};
    memcpy(c.car.model,p+32,32);memcpy(c.car.preset,p+64,32);c.car.frontend_key=wide(p+96);c.car.vehicle_key=wide(p+104);c.car.filter_bits=word(p+112);c.car.physics_level=word(p+116);
    for(unsigned i=0;i<139;i++)c.car.parts[i]=word(p+120+i*4);
    for(unsigned i=0;i<7;i++)c.car.upgrade_levels[i]=word(p+676+i*4);
    return c;
}
bool mw_career_garage_save(const MwCareerGarage *g,const MwCareerGarageSources *p,void *data,size_t bytes){
    if(!data||bytes!=MW_CAREER_GARAGE_SAVE_BYTES||!mw_career_garage_valid(g,p))return false;
    /* Large output is caller storage; all fallible validation precedes writes. */
    unsigned char *raw=data;memset(raw,0,bytes);memcpy(raw,"NGR1",4);put(raw+4,1);put(raw+8,(uint32_t)bytes);put(raw+16,g->alias_id);put(raw+20,g->count);put(raw+24,g->selected);put(raw+28,g->first_frontend_key);put(raw+32,p->rewards->crc);put(raw+36,word(p->opening->data+12));put(raw+40,25);put(raw+44,768);
    /* Version 2 uses three reserved bytes of each 768-byte ownership row.
       Retain byte-identical version 1 for garages with no impound state. */
    for(unsigned i=0;i<25;i++){
        unsigned char *row=raw+128+i*768;
        encode_car(row,g->cars+i);
        MwImpound status=g->impound[i];
        if(status.strikes||status.evades||status.wait)put(raw+4,2);
        row[704]=status.strikes;row[705]=status.evades;row[706]=status.wait;
    }
    put(raw+12,crc(raw+16,bytes-16));return true;
}
bool mw_career_garage_load(MwCareerGarage *out,const MwCareerGarageSources *p,uint32_t alias,const void *data,size_t bytes){
    if(!out||!sources(p)||!alias||!data||bytes!=MW_CAREER_GARAGE_SAVE_BYTES)return false;
    const unsigned char *raw=data;
    if(memcmp(raw,"NGR1",4)||(word(raw+4)!=1&&word(raw+4)!=2)||word(raw+8)!=bytes||word(raw+12)!=crc(raw+16,bytes-16)||word(raw+16)!=alias||word(raw+32)!=p->rewards->crc||word(raw+36)!=word(p->opening->data+12)||word(raw+40)!=25||word(raw+44)!=768||!zero(raw+48,80))return false;
    unsigned used=word(raw+4)==2?707:704;
    for(unsigned i=0;i<25;i++)if(!zero(raw+128+i*768+used,768-used))return false;
    /* Load-time heap staging avoids nesting large ownership objects on3DS's
       frame stack. No heap allocation occurs in getters or reward additions. */
    MwCareerGarage *g=calloc(1,sizeof(*g));if(!g)return false;
    g->alias_id=alias;g->count=word(raw+20);g->selected=word(raw+24);g->first_frontend_key=word(raw+28);
    for(unsigned i=0;i<25;i++){
        const unsigned char *row=raw+128+i*768;
        g->cars[i]=decode_car(row);
        g->impound[i]=(MwImpound){row[704],row[705],row[706]};
    }
    bool ok=mw_career_garage_valid(g,p);if(ok)*out=*g;free(g);return ok;
}
