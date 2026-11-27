#include "mw_career_rewards.h"
#include <string.h>
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint64_t wide(const unsigned char *p){return (uint64_t)word(p)|((uint64_t)word(p+4)<<32);}
static void put(unsigned char *p,uint32_t value){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(value>>(i*8));}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static const uint32_t groups[4]={0xbdaa5794u,0xe69d4f7cu,0x73272ed2u,0xc61c8d3au};
static uint32_t category(unsigned type){return type>=17&&type<=21?groups[0]:type>=13&&type<=16?groups[1]:type>=8&&type<=12?groups[2]:type>=1&&type<=7?groups[3]:0;}
static uint32_t pink_key(unsigned bin){
    uint32_t h=~0u;h=h*33u+'B';h=h*33u+'L';
    if(bin>=10)h=h*33u+'1';
    return h*33u+'0'+bin%10;
}
static const unsigned char *row(const MwCareerRewardsPack *p,unsigned bin){return p&&p->data&&bin>=2&&bin<=15?p->data+192+(bin-2)*832:NULL;}
static MwCareerRewardCard card(const unsigned char *p){return (MwCareerRewardCard){word(p),word(p+4),word(p+8),word(p+12),word(p+16),word(p+20)};}
static bool ascii_name(const unsigned char *p){
    unsigned i=0;for(;i<32&&p[i];i++)if(!((p[i]>='A'&&p[i]<='Z')||(p[i]>='a'&&p[i]<='z')||(p[i]>='0'&&p[i]<='9')||p[i]=='_'))return false;
    return i>0&&i<32;
}
bool mw_career_rewards_pack_open(MwCareerRewardsPack *out,const void *data,size_t bytes){
    if(!out||!data||bytes!=192+14*832)return false;
    const unsigned char *p=data;
    static const unsigned char identity[128]={0x7a,0xc9,0x81,0x13,0xd9,0x31,0xcd,0x90,0xc6,0x8d,0xbd,0xb8,0xe6,0xba,0x94,0xc6,0x43,0xee,0xf8,0x5a,0x9a,0xf0,0x76,0xa5,0xf2,0xe7,0x1a,0xc4,0x07,0x2d,0x9a,0xb6,0x5b,0x69,0xc4,0x4f,0xfc,0xfc,0x70,0x13,0xa3,0xf2,0x49,0x00,0xb3,0x36,0x17,0x00,0x2b,0x1f,0x68,0xf2,0x48,0x4a,0x91,0x08,0xda,0xa5,0xbf,0xe5,0xd7,0x2a,0xd2,0x0c,0x33,0xc5,0xea,0xe6,0x99,0xf8,0x71,0xbe,0xac,0x05,0x9b,0x69,0x32,0x47,0x5c,0xad,0x5e,0x9f,0x61,0x0b,0xb2,0xb2,0x29,0x8e,0x04,0x6d,0x04,0x37,0x57,0xb9,0x41,0x66,0xda,0x02,0x35,0x3d,0xe7,0x0d,0xea,0x3a,0x8a,0x51,0xd6,0x23,0x1e,0x4e,0xfd,0xe1,0x5a,0xb8,0xc5,0xc7,0x2e,0xed,0x61,0x19,0xa4,0x9b,0xc9,0xda,0xd2,0x0b,0x77,0x0b};
    if(memcmp(p,"NRP1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||word(p+16)!=14||word(p+20)!=832||word(p+24)!=6||word(p+28)!=139||memcmp(p+32,identity,sizeof(identity)))return false;
    for(unsigned i=0;i<4;i++)if(word(p+160+i*4)!=groups[i])return false;
    for(unsigned i=176;i<192;i++)if(p[i])return false;
    MwCareerRewardsPack v={p,bytes,word(p+12)};
    for(unsigned bin=2;bin<=15;bin++){
        const unsigned char *r=row(&v,bin);
        if(word(r)!=bin||!word(r+4)||word(r+8)!=pink_key(bin)||word(r+12)!=6||!ascii_name(r+16)||!ascii_name(r+48)||!wide(r+80)||!wide(r+88))return false;
        for(unsigned i=0;i<7;i++)if(word(r+804+i*4)>255)return false;
        unsigned mystery=0,pink=0;
        for(unsigned i=0;i<6;i++){
            MwCareerRewardCard c=card(r+660+i*24);
            if(!c.source_key||!category(c.type)||c.category_icon!=category(c.type)||!c.name)return false;
            if(c.category_icon==groups[0])mystery++;
            if(c.type==MW_REWARD_PINK_SLIP){if(c.value!=word(r+8))return false;pink++;}
            for(unsigned j=0;j<i;j++)if(word(r+660+j*24)==c.source_key)return false;
        }
        if(mystery!=3||pink!=1)return false;
    }
    *out=v;return true;
}
bool mw_career_rewards_car(const MwCareerRewardsPack *p,unsigned bin,MwCareerRewardCar *out){
    const unsigned char *r=row(p,bin);if(!r||!out)return false;
    MwCareerRewardCar c={.frontend_key=wide(r+80),.vehicle_key=wide(r+88),.filter_bits=word(r+96),.physics_level=word(r+100)};
    memcpy(c.model,r+16,32);memcpy(c.preset,r+48,32);
    for(unsigned i=0;i<139;i++)c.parts[i]=word(r+104+i*4);
    for(unsigned i=0;i<7;i++)c.upgrade_levels[i]=word(r+804+i*4);
    *out=c;return true;
}
bool mw_career_rewards_event(const MwCareerRewardsPack *p,unsigned bin,uint32_t *out){
    const unsigned char *r=row(p,bin);if(!r||!out)return false;
    *out=word(r+4);return true;
}
bool mw_career_rewards_random(uint32_t limit,uint32_t *state,uint32_t *value){
    if(!state||!value)return false;
    if(!limit){*value=0;return true;}
    uint32_t old=*state,a=old^0x1d872b41u,b=a^(a>>5),c=a^(b<<27);
    *state=b^c;*value=old%limit;return true;
}
static bool inventory_valid(const MwCareerRewardInventory owned[63]){
    for(unsigned i=0;i<63;i++)if(owned[i].type>21||owned[i].usable>1||(!owned[i].type&&owned[i].usable))return false;
    return true;
}
bool mw_career_rewards_prepare(MwCareerRewardState *out,const MwCareerRewardsPack *p,uint32_t alias,unsigned bin,uint32_t event,bool first,unsigned placing,unsigned mode,uint32_t seed,const MwCareerRewardInventory owned[63]){
    const unsigned char *r=row(p,bin);
    if(!out||!r||!alias||!event||word(r+4)!=event||!first||placing!=1||mode!=2||!owned||!inventory_valid(owned))return false;
    MwCareerRewardState s={.alias_id=alias,.pack_crc=p->crc,.event=event,.defeated_bin=bin,.prng_before=seed,.prng_after=seed};unsigned count=0;
    memcpy(s.owned,owned,sizeof(s.owned));
    for(unsigned group=0;group<4;group++)for(unsigned i=0;i<6;i++){
        MwCareerRewardCard c=card(r+660+i*24);
        if(c.category_icon==groups[group]){if(count>=6)return false;s.cards[count++]=c;}
    }
    if(count!=6)return false;
    for(unsigned i=0;i<3;i++){
        uint32_t at;if(!mw_career_rewards_random(3,&s.prng_after,&at))return false;
        MwCareerRewardCard old=s.cards[i];s.cards[i]=s.cards[at];s.cards[at]=old;
    }
    *out=s;return true;
}
unsigned mw_career_rewards_selected(const MwCareerRewardState *s){
    if(!s)return 0;
    unsigned count=0;for(unsigned i=0;i<6;i++)count+=(s->selected_mask>>i)&1u;return count;
}
bool mw_career_rewards_ready_to_confirm(const MwCareerRewardState *s){return s&&!s->confirmed&&!(s->selected_mask&~63u)&&mw_career_rewards_selected(s)==2;}
bool mw_career_rewards_confirm(MwCareerRewardState *s){
    if(!mw_career_rewards_ready_to_confirm(s))return false;
    s->confirmed=true;return true;
}
bool mw_career_rewards_done(const MwCareerRewardState *s){return s&&s->confirmed&&!(s->selected_mask&~63u)&&mw_career_rewards_selected(s)==2;}
static bool valid(const MwCareerRewardState *s,const MwCareerRewardsPack *p){
    if(!s||!p||!p->data||!s->alias_id||s->pack_crc!=p->crc||(s->selected_mask&~63u)||mw_career_rewards_selected(s)>2||
       (s->confirmed&&mw_career_rewards_selected(s)!=2)||!inventory_valid(s->owned))return false;
    MwCareerRewardState canonical;
    if(!mw_career_rewards_prepare(&canonical,p,s->alias_id,s->defeated_bin,s->event,true,1,2,s->prng_before,s->owned)||canonical.prng_after!=s->prng_after||memcmp(canonical.cards,s->cards,sizeof(s->cards)))return false;
    return true;
}
bool mw_career_rewards_choose(const MwCareerRewardState *s,const MwCareerRewardsPack *p,unsigned slot,MwCareerRewardState *trial,MwCareerRewardCommand *out){
    if(!trial||!out||!valid(s,p)||s->confirmed||slot>=6||(s->selected_mask&(1u<<slot))||mw_career_rewards_selected(s)>=2)return false;
    MwCareerRewardState next=*s;MwCareerRewardCard c=s->cards[slot];
    MwCareerRewardCommand command={.alias_id=s->alias_id,.event=s->event,.slot=slot,.source_key=c.source_key,.type=c.type,.value=c.value,.inventory_slot=UINT32_MAX};
    next.selected_mask|=1u<<slot;
    if(c.type==MW_REWARD_PINK_SLIP){
        command.effect=MW_REWARD_EFFECT_CAR;command.create_filter_bits=0x000f0002;command.owned_filter_or=0x40;
        if(!mw_career_rewards_car(p,s->defeated_bin,&command.car))return false;
    }else if(c.type==MW_REWARD_CASH)command.effect=MW_REWARD_EFFECT_CASH;
    else{
        command.effect=MW_REWARD_EFFECT_INVENTORY;command.inventory_full=true;
        for(unsigned i=0;i<63;i++)if(!next.owned[i].type){next.owned[i]=(MwCareerRewardInventory){c.type,c.value,1};command.inventory_slot=i;command.inventory_full=false;break;}
    }
    *trial=next;*out=command;return true;
}
unsigned mw_career_rewards_inventory_count(const MwCareerRewardState *s,unsigned type,uint32_t value){
    if(!s||!type||type>21)return 0;
    unsigned count=0;for(unsigned i=0;i<63;i++)if(s->owned[i].type==type&&s->owned[i].usable==1&&(s->owned[i].value==value||(type==MW_REWARD_VINYL&&value==0)))count++;
    return count;
}
bool mw_career_rewards_inventory_use(MwCareerRewardState *s,unsigned type,uint32_t value){
    if(!s||!type||type>21)return false;
    for(unsigned i=0;i<63;i++)if(s->owned[i].type==type&&s->owned[i].value==value&&s->owned[i].usable==1){s->owned[i].type=0;s->owned[i].usable=0;return true;}
    return false;
}
bool mw_career_rewards_save(const MwCareerRewardState *s,const MwCareerRewardsPack *p,void *data,size_t bytes){
    if(!data||bytes!=MW_REWARD_SAVE_BYTES||!valid(s,p))return false;
    unsigned char raw[MW_REWARD_SAVE_BYTES]={0};memcpy(raw,"NRW1",4);put(raw+4,1);put(raw+8,sizeof(raw));
    uint32_t fields[]={s->alias_id,s->pack_crc,s->event,s->defeated_bin,s->prng_before,s->prng_after,s->selected_mask,6};
    for(unsigned i=0;i<8;i++)put(raw+16+i*4,fields[i]);
    put(raw+48,(unsigned)s->confirmed);
    for(unsigned i=0;i<6;i++){
        const MwCareerRewardCard *c=s->cards+i;uint32_t values[]={c->source_key,c->type,c->value,c->category_icon,c->icon,c->name};
        for(unsigned j=0;j<6;j++)put(raw+64+i*24+j*4,values[j]);
    }
    for(unsigned i=0;i<63;i++){put(raw+208+i*12,s->owned[i].type);put(raw+212+i*12,s->owned[i].value);put(raw+216+i*12,s->owned[i].usable);}
    put(raw+12,crc(raw+16,sizeof(raw)-16));memcpy(data,raw,sizeof(raw));return true;
}
bool mw_career_rewards_load(MwCareerRewardState *out,const MwCareerRewardsPack *p,uint32_t alias,const void *data,size_t bytes){
    if(!out||!p||!p->data||!alias||!data||bytes!=MW_REWARD_SAVE_BYTES)return false;
    const unsigned char *raw=data;
    if(memcmp(raw,"NRW1",4)||word(raw+4)!=1||word(raw+8)!=bytes||word(raw+12)!=crc(raw+16,bytes-16)||word(raw+16)!=alias||word(raw+44)!=6)return false;
    if(word(raw+48)>1)return false;
    for(unsigned i=52;i<64;i++)if(raw[i])return false;
    for(unsigned i=964;i<bytes;i++)if(raw[i])return false;
    MwCareerRewardState s={.alias_id=word(raw+16),.pack_crc=word(raw+20),.event=word(raw+24),.defeated_bin=word(raw+28),.prng_before=word(raw+32),.prng_after=word(raw+36),.selected_mask=word(raw+40),.confirmed=!!word(raw+48)};
    for(unsigned i=0;i<6;i++)s.cards[i]=card(raw+64+i*24);
    for(unsigned i=0;i<63;i++)s.owned[i]=(MwCareerRewardInventory){word(raw+208+i*12),word(raw+212+i*12),word(raw+216+i*12)};
    if(!valid(&s,p))return false;
    *out=s;return true;
}
