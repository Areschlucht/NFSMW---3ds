#include "mw_career_rewards.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static void put(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));}
static void roundtrip(const MwCareerRewardState *s,const MwCareerRewardsPack *p){
    unsigned char bytes[MW_REWARD_SAVE_BYTES],again[MW_REWARD_SAVE_BYTES];MwCareerRewardState copy;
    assert(mw_career_rewards_save(s,p,bytes,sizeof(bytes)));
    assert(mw_career_rewards_load(&copy,p,s->alias_id,bytes,sizeof(bytes)));
    assert(mw_career_rewards_save(&copy,p,again,sizeof(again))&&!memcmp(bytes,again,sizeof(bytes)));
}
static unsigned find(const MwCareerRewardState *s,unsigned type){for(unsigned i=0;i<6;i++)if(s->cards[i].type==type)return i;assert(0);return 0;}
int main(int argc,char **argv){
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);unsigned char raw[20000];size_t bytes=fread(raw,1,sizeof(raw),f);assert(!ferror(f)&&fclose(f)==0);
    MwCareerRewardsPack p;assert(mw_career_rewards_pack_open(&p,raw,bytes));
    MwCareerRewardInventory empty[63]={0};
    for(unsigned bin=2;bin<=15;bin++){
        uint32_t event;assert(mw_career_rewards_event(&p,bin,&event));MwCareerRewardState s;
        assert(mw_career_rewards_prepare(&s,&p,123,bin,event,true,1,2,bin,empty));roundtrip(&s,&p);
        MwCareerRewardCar car;assert(mw_career_rewards_car(&p,bin,&car));assert(car.model[0]&&car.preset[0]&&car.frontend_key&&car.vehicle_key);
        assert(!mw_career_rewards_done(&s)&&!mw_career_rewards_ready_to_confirm(&s)&&!mw_career_rewards_confirm(&s));
        MwCareerRewardState sentinel;memset(&sentinel,0x5a,sizeof(sentinel));MwCareerRewardState before=sentinel;
        assert(!mw_career_rewards_prepare(&sentinel,&p,123,bin,event,false,1,2,0,empty)&&!memcmp(&sentinel,&before,sizeof(before)));
        assert(!mw_career_rewards_prepare(&sentinel,&p,123,bin,event,true,2,2,0,empty)&&!memcmp(&sentinel,&before,sizeof(before)));
        assert(!mw_career_rewards_prepare(&sentinel,&p,123,bin,event,true,1,1,0,empty)&&!memcmp(&sentinel,&before,sizeof(before)));
    }
    uint32_t event;assert(!mw_career_rewards_event(&p,1,&event));assert(mw_career_rewards_event(&p,15,&event)&&event==0x5a736888);
    MwCareerRewardState s,next;assert(mw_career_rewards_prepare(&s,&p,123,15,event,true,1,2,0x12345678,empty));
    unsigned pink=find(&s,18),cash=find(&s,19);MwCareerRewardCommand command;
    assert(mw_career_rewards_choose(&s,&p,pink,&next,&command));assert(command.effect==MW_REWARD_EFFECT_CAR&&command.value==0x136253&&command.create_filter_bits==0x000f0002&&command.owned_filter_or==0x40);
    assert(!strcmp(command.car.model,"GTI")&&!strcmp(command.car.preset,"BL15")&&command.car.frontend_key==0x79054b53&&command.car.vehicle_key==0x79054b53);
    assert(command.car.upgrade_levels[MW_REWARD_UPGRADE_ENGINE]==1&&command.car.upgrade_levels[MW_REWARD_UPGRADE_TRANSMISSION]==1&&command.car.upgrade_levels[MW_REWARD_UPGRADE_NOS]==0);
    assert(!s.selected_mask&&next.selected_mask==(1u<<pink)); /* caller owns external car creation before commit */
    s=next;roundtrip(&s,&p);
    MwCareerRewardState unchanged;memset(&unchanged,0x5a,sizeof(unchanged));MwCareerRewardState old=unchanged;
    assert(!mw_career_rewards_choose(&s,&p,pink,&unchanged,&command)&&!memcmp(&unchanged,&old,sizeof(old)));
    assert(mw_career_rewards_choose(&s,&p,cash,&next,&command)&&command.effect==MW_REWARD_EFFECT_CASH&&command.value==10000);
    assert(!mw_career_rewards_done(&next)&&mw_career_rewards_ready_to_confirm(&next));
    s=next;roundtrip(&s,&p);assert(!mw_career_rewards_choose(&s,&p,3,&unchanged,&command));
    assert(mw_career_rewards_confirm(&s)&&mw_career_rewards_done(&s));assert(!mw_career_rewards_confirm(&s));roundtrip(&s,&p);
    unsigned char save[MW_REWARD_SAVE_BYTES];assert(mw_career_rewards_save(&s,&p,save,sizeof(save)));
    assert(!mw_career_rewards_load(&unchanged,&p,124,save,sizeof(save))&&!memcmp(&unchanged,&old,sizeof(old)));
    for(unsigned i=0;i<sizeof(save);i++){save[i]^=1;assert(!mw_career_rewards_load(&unchanged,&p,123,save,sizeof(save))&&!memcmp(&unchanged,&old,sizeof(old)));save[i]^=1;}
    unsigned offsets[]={28,36,40,48,64,964};uint32_t values[]={1,0,63,2,0,1};
    for(unsigned i=0;i<6;i++){
        unsigned char bad[sizeof(save)];memcpy(bad,save,sizeof(bad));put(bad+offsets[i],values[i]);put(bad+12,crc(bad+16,sizeof(bad)-16));
        assert(!mw_career_rewards_load(&unchanged,&p,123,bad,sizeof(bad))&&!memcmp(&unchanged,&old,sizeof(old)));
    }
    assert(mw_career_rewards_prepare(&s,&p,123,15,event,true,1,2,0,empty));unsigned jail=find(&s,17);
    assert(mw_career_rewards_choose(&s,&p,jail,&next,&command)&&command.effect==MW_REWARD_EFFECT_INVENTORY&&!command.inventory_full&&command.inventory_slot==0);
    assert(mw_career_rewards_inventory_count(&next,17,0)==1&&mw_career_rewards_inventory_use(&next,17,0)&&mw_career_rewards_inventory_count(&next,17,0)==0);
    MwCareerRewardInventory full[63];for(unsigned i=0;i<63;i++)full[i]=(MwCareerRewardInventory){1,i,1};
    assert(mw_career_rewards_prepare(&s,&p,123,15,event,true,1,2,0,full));jail=find(&s,17);
    assert(mw_career_rewards_choose(&s,&p,jail,&next,&command)&&command.inventory_full&&command.inventory_slot==UINT32_MAX&&!memcmp(s.owned,next.owned,sizeof(s.owned)));
    next.owned[0]=(MwCareerRewardInventory){14,3,1};next.owned[1]=(MwCareerRewardInventory){14,9,1};
    assert(mw_career_rewards_inventory_count(&next,14,0)==2&&mw_career_rewards_inventory_count(&next,14,3)==1&&!mw_career_rewards_inventory_use(&next,14,0));
    uint32_t seed=0x12345678,output=1;assert(mw_career_rewards_random(0,&seed,&output)&&seed==0x12345678&&output==0);
    puts("career rewards: first-win entitlement, original PRNG/order, two choices+confirmation, real preset commands, inventory and Alias/save rollback PASS");return 0;
}
