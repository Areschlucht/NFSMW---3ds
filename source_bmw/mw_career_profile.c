#include "mw_career_profile.h"
#include <stdlib.h>
#include <string.h>
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool zero(const unsigned char *p,size_t n){while(n--)if(*p++)return false;return true;}
static bool sources(const MwCareerProfileSources *p){
    if(!p||!p->progression||!p->progression->data||!p->garage.opening||!p->garage.opening->data||!p->garage.vehicles||!p->garage.vehicles->data||!p->garage.rewards||!p->garage.rewards->data)return false;
    if(p->series&&(!p->series->data||memcmp(p->series->data+32,p->progression->data+32,96)))return false;
    if(p->rivals&&(!p->rivals->data||memcmp(p->rivals->data+32,p->progression->data+32,32)||memcmp(p->rivals->data+96,p->progression->data+96,32)))return false;
    if(!!p->baseline!=!!p->awards)return false;
    if(p->baseline&&(!p->baseline->data||!p->awards->data||memcmp(p->baseline->data+32,p->awards->data+32,96)||
        memcmp(p->baseline->data+32,p->progression->data+96,32)||memcmp(p->baseline->data+64,p->progression->data+32,32)||memcmp(p->baseline->data+96,p->progression->data+64,32)))return false;
    return true;
}
static bool unlock_bank_valid(const MwCareerProfile *s,const MwCareerProfileSources *p){
    if(!s->unlocks_present)return !s->unlock_initial_pending&&!s->unlock_baseline_crc&&!s->unlock_awards_crc&&!s->unlock_entered_mask&&zero((const unsigned char *)&s->unlocks,sizeof(s->unlocks));
    if(!p->baseline||!s->unlocks.initialized||s->unlock_baseline_crc!=word(p->baseline->data+12)||s->unlock_awards_crc!=word(p->awards->data+12))return false;
    if(s->unlock_initial_pending){
        if(s->unlock_entered_mask||s->ledger.current_bin!=15||s->ledger.phase!=MW_LEDGER_ROAM||s->ledger.run_serial||s->ledger.won_count||s->ledger.active_run||s->rewards_present||s->pending_event)return false;
    }else if(s->unlock_entered_mask!=s->ledger.entered_mask)return false;
    /* Replay recorded commands only to validate owned history. Never use the
       current bin or won-event set to manufacture history for an old save. */
    MwShopUnlockBank expected;mw_shop_unlock_default(&expected);
    for(unsigned bin=15;bin;bin--)if(s->unlock_entered_mask&(1u<<(bin-1)))
        if(!mw_shop_baseline_apply_parts(p->baseline,p->awards,bin,&expected,&expected))return false;
    return !memcmp(expected.records,s->unlocks.records,sizeof(expected.records))&&!memcmp(expected.maximum,s->unlocks.maximum,sizeof(expected.maximum));
}
static bool won(const MwCareerLedger *s,uint32_t event){for(unsigned i=0;i<s->won_count;i++)if(s->won[i]==event)return true;return false;}
static bool reward_bin(const MwCareerRewardsPack *p,uint32_t event,unsigned *bin){for(unsigned i=2;i<=15;i++){uint32_t key;if(!mw_career_rewards_event(p,i,&key))return false;if(key==event){*bin=i;return true;}}return false;}
static bool no_rewards(const MwCareerRewardState *r){
    if(r->alias_id||r->pack_crc||r->event||r->defeated_bin||r->prng_before||r->prng_after||r->selected_mask||r->confirmed)return false;
    for(unsigned i=0;i<6;i++)if(r->cards[i].source_key||r->cards[i].type||r->cards[i].value||r->cards[i].category_icon||r->cards[i].icon||r->cards[i].name)return false;
    for(unsigned i=0;i<63;i++)if(r->owned[i].type||r->owned[i].value||r->owned[i].usable)return false;
    return true;
}
bool mw_career_profile_valid(const MwCareerProfile *s,const MwCareerProfileSources *p){
    if(!s||!sources(p)||!s->generation||!s->ledger.alias_id||s->garage.alias_id!=s->ledger.alias_id||!mw_career_garage_valid(&s->garage,&p->garage))return false;
    if(!unlock_bank_valid(s,p))return false;
    if((s->challenge_inbox&~0x7fffu)||(s->challenge_read&~s->challenge_inbox)||(s->challenge_inbox&~s->ledger.rival_unlocked_mask))return false;
    if(s->rivals_crc||s->challenge_inbox||s->challenge_read){
        if(!p->rivals||!p->rivals->data||s->rivals_crc!=p->rivals->crc)return false;
        for(unsigned i=1;i<=15;i++)if(s->challenge_inbox&(1u<<(i-1))){MwCareerRival r;if(!mw_career_rivals_get(p->rivals,i,&r)||r.sms_id==UINT32_MAX||!r.sms_id)return false;}
    }
    if(s->finished_placing>64||(s->finished_placing&&!s->ledger.result_finished))return false;
    if(s->pending_event){
        MwCareerSeriesTransition plan;
        if(!p->series||s->series_crc!=p->series->crc||s->pending_event!=s->ledger.active_event||!s->pending_run||s->pending_run!=s->ledger.active_run||s->pending_context>7||(!(s->pending_context&2)&&!s->ledger.result_finished)||!mw_career_series_done(p->series,s->pending_event,!!(s->pending_context&1),!!(s->pending_context&2),!!(s->pending_context&4),&plan)||s->pending_activity!=plan.commands[3].argument)return false;
    }else if(s->series_crc||s->pending_activity||s->pending_context||s->pending_run)return false;
    unsigned char ledger[MW_CAREER_LEDGER_SAVE_BYTES];if(!mw_career_ledger_save(&s->ledger,p->progression,ledger,sizeof(ledger)))return false;
    if(s->rewards_present){
        unsigned char rewards[MW_REWARD_SAVE_BYTES];
        if(s->rewards.alias_id!=s->ledger.alias_id||!mw_career_rewards_save(&s->rewards,p->garage.rewards,rewards,sizeof(rewards))||!won(&s->ledger,s->rewards.event)||!(s->ledger.entered_mask&(1u<<(s->rewards.defeated_bin-1))))return false;
        if(!s->rewards.confirmed){
            if(s->rewards.defeated_bin==s->ledger.current_bin){if(s->ledger.phase!=MW_LEDGER_ROAM&&s->ledger.phase!=MW_LEDGER_RIVAL_DONE)return false;}
            else if(s->rewards.defeated_bin==s->ledger.current_bin+1){if(s->ledger.phase!=MW_LEDGER_MARKERS)return false;}
            else return false;
        }
        if(s->ledger.phase==MW_LEDGER_MARKERS&&(s->rewards.confirmed||s->rewards.defeated_bin!=s->ledger.current_bin+1))return false;
        if(s->ledger.phase>=MW_LEDGER_REGION_UNLOCK&&(!s->rewards.confirmed||s->rewards.defeated_bin!=s->ledger.current_bin+1))return false;
        for(unsigned slot=0;slot<6;slot++)if((s->rewards.selected_mask&(1u<<slot))&&s->rewards.cards[slot].type==18){
            unsigned owned=0;for(unsigned i=0;i<25;i++)if(s->garage.cars[i].kind==MW_GARAGE_RIVAL_PRESET&&s->garage.cars[i].reward_event==s->rewards.event&&s->garage.cars[i].reward_slot==slot)owned++;
            if(owned!=1)return false;
        }
    }else if(!no_rewards(&s->rewards)||s->ledger.phase>=MW_LEDGER_MARKERS)return false;
    for(unsigned i=0;i<25;i++)if(s->garage.cars[i].kind==MW_GARAGE_RIVAL_PRESET){
        const MwCareerGarageCar *c=s->garage.cars+i;unsigned bin;
        if(!s->rewards_present||!won(&s->ledger,c->reward_event)||!reward_bin(p->garage.rewards,c->reward_event,&bin)||!(s->ledger.done_mask&(1u<<(bin-1))))return false;
        if(c->reward_event==s->rewards.event&&(!(s->rewards.selected_mask&(1u<<c->reward_slot))||s->rewards.cards[c->reward_slot].type!=18))return false;
    }
    return true;
}
bool mw_career_profile_start(MwCareerProfile *out,const MwCareerProfileSources *p,const MwCareer *opening,uint32_t flags,uint32_t source_prng){
    if(!out||!sources(p)||!opening)return false;
    MwCareerProfile *s=calloc(1,sizeof(*s));if(!s)return false;
    bool ok=mw_career_garage_start(&s->garage,&p->garage,opening)&&mw_career_ledger_start(&s->ledger,p->progression,opening->alias_id,opening->cash,flags);
    s->generation=1;s->source_prng=source_prng;
    if(ok&&p->baseline){
        mw_shop_unlock_default(&s->unlocks);s->unlocks_present=true;s->unlock_initial_pending=true;
        s->unlock_baseline_crc=word(p->baseline->data+12);s->unlock_awards_crc=word(p->awards->data+12);
    }
    if(ok)ok=mw_career_profile_valid(s,p);
    if(ok)*out=*s;
    free(s);return ok;
}
static bool trial_ready(const MwCareerProfile *s,const MwCareerProfileSources *p,const MwCareerProfile *out){return out&&out!=s&&mw_career_profile_valid(s,p)&&s->generation!=UINT64_MAX;}
bool mw_career_profile_enter_initial_bin(const MwCareerProfile *s,const MwCareerProfileSources *p,MwCareerProfile *out){
    if(!trial_ready(s,p,out)||!s->unlocks_present||!s->unlock_initial_pending)return false;
    MwShopUnlockBank bank;
    if(!mw_shop_baseline_apply_parts(p->baseline,p->awards,15,&s->unlocks,&bank))return false;
    *out=*s;out->unlocks=bank;out->unlock_entered_mask=1u<<14;out->unlock_initial_pending=false;out->generation++;return true;
}
bool mw_career_profile_begin_race(const MwCareerProfile *s,const MwCareerProfileSources *p,uint32_t event,MwCareerProfile *out,uint64_t *run){
    if(!run||!trial_ready(s,p,out)||s->unlock_initial_pending)return false;
    MwCareerLedger ledger=s->ledger;uint64_t serial;
    if(s->pending_event){
        if(!s->pending_activity||event!=s->pending_activity||!mw_career_ledger_cancel_race(&ledger))return false;
    }
    if(!mw_career_ledger_begin_race(&ledger,p->progression,event,&serial))return false;
    *out=*s;out->ledger=ledger;out->generation++;out->series_crc=out->pending_event=out->pending_activity=out->pending_context=out->finished_placing=0;out->pending_run=0;*run=serial;return true;
}
bool mw_career_profile_queue_done(const MwCareerProfile *s,const MwCareerProfileSources *p,bool career,bool abandoned,bool running,MwCareerProfile *out){
    if(!trial_ready(s,p,out)||!p->series||s->pending_event||!s->ledger.active_run||!s->ledger.active_event||(!abandoned&&!s->ledger.result_finished))return false;
    MwCareerSeriesTransition plan;if(!mw_career_series_done(p->series,s->ledger.active_event,career,abandoned,running,&plan))return false;
    *out=*s;out->series_crc=p->series->crc;out->pending_event=s->ledger.active_event;out->pending_activity=plan.commands[3].argument;out->pending_run=s->ledger.active_run;out->pending_context=(career?1u:0u)|(abandoned?2u:0u)|(running?4u:0u);out->generation++;return true;
}
bool mw_career_profile_pending_transition(const MwCareerProfile *s,const MwCareerProfileSources *p,MwCareerSeriesTransition *out){
    if(!out||!mw_career_profile_valid(s,p)||!s->pending_event)return false;
    return mw_career_series_done(p->series,s->pending_event,!!(s->pending_context&1),!!(s->pending_context&2),!!(s->pending_context&4),out);
}
bool mw_career_profile_acknowledge_roam(const MwCareerProfile *s,const MwCareerProfileSources *p,MwCareerProfile *out){
    MwCareerSeriesTransition plan;
    if(!trial_ready(s,p,out)||!mw_career_profile_pending_transition(s,p,&plan)||plan.commands[3].action!=MW_SERIES_SET_ROAMING)return false;
    MwCareerLedger ledger=s->ledger;if(!mw_career_ledger_cancel_race(&ledger))return false;
    *out=*s;out->ledger=ledger;out->series_crc=out->pending_event=out->pending_activity=out->pending_context=out->finished_placing=0;out->pending_run=0;out->generation++;return true;
}
bool mw_career_profile_cancel_race(const MwCareerProfile *s,const MwCareerProfileSources *p,MwCareerProfile *out){
    if(!trial_ready(s,p,out)||s->pending_event)return false;
    MwCareerLedger ledger=s->ledger;if(!mw_career_ledger_cancel_race(&ledger))return false;
    *out=*s;out->ledger=ledger;out->finished_placing=0;out->generation++;return true;
}
bool mw_career_profile_source_progress(const MwCareerProfile *s,const MwCareerProfileSources *p,unsigned bin,uint32_t challenges,uint32_t bounty,MwCareerProfile *out){
    if(!trial_ready(s,p,out))return false;
    MwCareerLedger ledger=s->ledger;if(!mw_career_ledger_source_progress(&ledger,bin,challenges,bounty))return false;
    *out=*s;out->ledger=ledger;out->generation++;return true;
}
bool mw_career_profile_rival_unlocked(const MwCareerProfile *s,const MwCareerProfileSources *p,MwCareerProfile *out){
    if(!trial_ready(s,p,out))return false;
    MwCareerLedger ledger=s->ledger;if(!mw_career_ledger_rival_unlocked(&ledger,p->progression))return false;
    *out=*s;out->ledger=ledger;out->generation++;return true;
}
bool mw_career_profile_deliver_challenge(const MwCareerProfile *s,const MwCareerProfileSources *p,MwCareerProfile *out){
    if(!trial_ready(s,p,out)||!p->rivals||s->ledger.current_bin<2)return false;
    MwCareerRival rival;MwCareerBin bin;
    if(!mw_career_rivals_get(p->rivals,s->ledger.current_bin,&rival)||!mw_career_progression_bin(p->progression,s->ledger.current_bin,&bin)||rival.bin_key!=bin.key||rival.sms_id==UINT32_MAX||!rival.sms_id)return false;
    MwCareerLedger ledger=s->ledger;if(!mw_career_ledger_rival_unlocked(&ledger,p->progression))return false;
    *out=*s;out->ledger=ledger;out->rivals_crc=p->rivals->crc;out->challenge_inbox|=1u<<(rival.bin-1);out->generation++;return true;
}
bool mw_career_profile_read_challenge(const MwCareerProfile *s,const MwCareerProfileSources *p,unsigned bin,MwCareerProfile *out){
    if(!trial_ready(s,p,out)||bin<1||bin>15||!(s->challenge_inbox&(1u<<(bin-1))))return false;
    *out=*s;out->challenge_read|=1u<<(bin-1);out->generation++;return true;
}
bool mw_career_profile_accept_rival_done(const MwCareerProfile *s,const MwCareerProfileSources *p,MwCareerProfile *out){
    if(!trial_ready(s,p,out)||s->pending_event||!s->rewards_present||s->rewards.confirmed||s->rewards.defeated_bin!=s->ledger.current_bin)return false;
    MwCareerLedger ledger=s->ledger;if(!mw_career_ledger_accept_rival_done(&ledger,p->progression))return false;
    MwShopUnlockBank bank=s->unlocks;
    if(s->unlocks_present&&!mw_shop_baseline_apply_parts(p->baseline,p->awards,ledger.current_bin,&s->unlocks,&bank))return false;
    *out=*s;out->ledger=ledger;out->finished_placing=0;out->generation++;
    if(s->unlocks_present){out->unlocks=bank;out->unlock_entered_mask|=1u<<(ledger.current_bin-1);}
    return true;
}
bool mw_career_profile_finish_race(const MwCareerProfile *s,const MwCareerProfileSources *p,uint64_t run,uint32_t event,unsigned placing,unsigned controller,unsigned mode,MwCareerProfile *out,MwCareerLedgerResult *result){
    if(!out||out==s||!result||!mw_career_profile_valid(s,p)||s->generation==UINT64_MAX)return false;
    MwCareerLedger next=s->ledger;MwCareerLedgerResult r;
    if(!mw_career_ledger_finish_race(&next,p->progression,run,event,placing,controller,mode,&r))return false;
    bool offer_present=false;MwCareerRewardState offer;unsigned bin=0;
    if(r.first_event_win&&reward_bin(p->garage.rewards,event,&bin)){
        if(bin!=s->ledger.current_bin||(s->rewards_present&&!s->rewards.confirmed))return false;
        MwCareerRewardInventory empty[63]={0};const MwCareerRewardInventory *owned=s->rewards_present?s->rewards.owned:empty;
        if(!mw_career_rewards_prepare(&offer,p->garage.rewards,s->ledger.alias_id,bin,event,true,placing,mode,s->source_prng,owned))return false;
        offer_present=true;
    }
    *out=*s;out->ledger=next;out->finished_placing=placing;out->generation++;
    if(offer_present){out->rewards=offer;out->rewards_present=true;out->source_prng=offer.prng_after;}
    *result=r;return true;
}
bool mw_career_profile_claim_reward(const MwCareerProfile *s,const MwCareerProfileSources *p,unsigned slot,MwCareerProfile *out,MwCareerRewardCommand *result){
    if(!out||out==s||!result||!mw_career_profile_valid(s,p)||s->generation==UINT64_MAX||s->ledger.phase!=MW_LEDGER_MARKERS||!s->rewards_present||s->rewards.defeated_bin!=s->ledger.current_bin+1)return false;
    MwCareerProfile *next=malloc(sizeof(*next));if(!next)return false;*next=*s;
    MwCareerRewardCommand command;bool ok=mw_career_rewards_choose(&s->rewards,p->garage.rewards,slot,&next->rewards,&command);
    if(ok){
        if(command.effect==MW_REWARD_EFFECT_CASH)next->ledger.cash+=command.value;
        else if(command.effect==MW_REWARD_EFFECT_CAR){uint32_t handle;ok=mw_career_garage_add_reward(&next->garage,&p->garage,&command,&handle);}
        else if(command.effect!=MW_REWARD_EFFECT_INVENTORY)ok=false;
    }
    if(ok){next->generation++;ok=mw_career_profile_valid(next,p);}
    if(ok){*out=*next;*result=command;}
    free(next);return ok;
}
bool mw_career_profile_confirm_rewards(const MwCareerProfile *s,const MwCareerProfileSources *p,bool autosave,MwCareerProfile *out){
    if(!out||out==s||!mw_career_profile_valid(s,p)||s->generation==UINT64_MAX||s->ledger.phase!=MW_LEDGER_MARKERS||!s->rewards_present)return false;
    MwCareerRewardState rewards=s->rewards;MwCareerLedger ledger=s->ledger;
    if(!mw_career_rewards_confirm(&rewards)||!mw_career_rewards_done(&rewards)||!mw_career_ledger_flow_finished(&ledger,autosave))return false;
    *out=*s;out->rewards=rewards;out->ledger=ledger;out->generation++;return true;
}
bool mw_career_profile_flow_finished(const MwCareerProfile *s,const MwCareerProfileSources *p,bool autosave,MwCareerProfile *out){
    if(!trial_ready(s,p,out)||s->ledger.phase==MW_LEDGER_MARKERS)return false;
    MwCareerLedger ledger=s->ledger;if(!mw_career_ledger_flow_finished(&ledger,autosave))return false;
    *out=*s;out->ledger=ledger;out->generation++;return true;
}
bool mw_career_profile_select_car(const MwCareerProfile *s,const MwCareerProfileSources *p,uint32_t handle,MwCareerProfile *out){
    if(!trial_ready(s,p,out)||s->ledger.phase!=MW_LEDGER_ROAM||s->ledger.active_run||handle>=25||s->garage.cars[handle].kind==MW_GARAGE_EMPTY||!(s->garage.cars[handle].filter_bits&2))return false;
    *out=*s;out->garage.selected=handle;out->generation++;return true;
}
bool mw_career_profile_save(const MwCareerProfile *s,const MwCareerProfileSources *p,void *data,size_t bytes){
    if(!data||bytes!=MW_CAREER_PROFILE_SAVE_BYTES||!mw_career_profile_valid(s,p))return false;
    unsigned char *raw=data;memset(raw,0,bytes);memcpy(raw,"NPS1",4);put(raw+4,2);put(raw+8,(uint32_t)bytes);put(raw+16,s->ledger.alias_id);put(raw+20,word(p->progression->data+12));put(raw+24,p->garage.rewards->crc);put(raw+28,word(p->garage.opening->data+12));put(raw+32,(uint32_t)s->generation);put(raw+36,(uint32_t)(s->generation>>32));put(raw+40,s->source_prng);put(raw+44,(unsigned)s->rewards_present);
    put(raw+72,s->rivals_crc);put(raw+76,s->challenge_inbox);put(raw+80,s->challenge_read);
    put(raw+84,s->series_crc);put(raw+88,s->pending_event);put(raw+92,s->pending_activity);put(raw+96,(uint32_t)s->pending_run);put(raw+100,(uint32_t)(s->pending_run>>32));put(raw+104,s->pending_context);put(raw+108,s->finished_placing);
    put(raw+48,128);put(raw+52,2048);put(raw+56,2176);put(raw+60,1024);put(raw+64,3200);put(raw+68,19328);
    put(raw+112,MW_CAREER_PROFILE_LEGACY_SAVE_BYTES);put(raw+116,576);put(raw+120,(unsigned)s->unlocks_present);
    if(s->unlocks_present){
        unsigned char *bank=raw+MW_CAREER_PROFILE_LEGACY_SAVE_BYTES;memcpy(bank,"NUB1",4);put(bank+4,1);put(bank+8,576);
        put(bank+16,s->unlock_baseline_crc);put(bank+20,s->unlock_awards_crc);put(bank+24,s->unlock_entered_mask);put(bank+28,(unsigned)s->unlock_initial_pending);
        memcpy(bank+32,s->unlocks.records,456);memcpy(bank+488,s->unlocks.maximum,57);put(bank+12,crc(bank+16,560));
    }
    if(!mw_career_ledger_save(&s->ledger,p->progression,raw+128,2048)||(s->rewards_present&&!mw_career_rewards_save(&s->rewards,p->garage.rewards,raw+2176,1024))||!mw_career_garage_save(&s->garage,&p->garage,raw+3200,19328))return false;
    put(raw+12,crc(raw+16,bytes-16));return true;
}
bool mw_career_profile_load(MwCareerProfile *out,const MwCareerProfileSources *p,uint32_t alias,const void *data,size_t bytes){
    if(!out||!sources(p)||!alias||!data||(bytes!=MW_CAREER_PROFILE_SAVE_BYTES&&bytes!=MW_CAREER_PROFILE_LEGACY_SAVE_BYTES))return false;
    const unsigned char *raw=data;
    bool legacy=bytes==MW_CAREER_PROFILE_LEGACY_SAVE_BYTES;
    if(memcmp(raw,"NPS1",4)||word(raw+4)!=(legacy?1u:2u)||word(raw+8)!=bytes||word(raw+12)!=crc(raw+16,bytes-16)||word(raw+16)!=alias||word(raw+20)!=word(p->progression->data+12)||word(raw+24)!=p->garage.rewards->crc||word(raw+28)!=word(p->garage.opening->data+12)||word(raw+44)>1||word(raw+48)!=128||word(raw+52)!=2048||word(raw+56)!=2176||word(raw+60)!=1024||word(raw+64)!=3200||word(raw+68)!=19328)return false;
    if(legacy){if(!zero(raw+112,16))return false;}
    else if(word(raw+112)!=MW_CAREER_PROFILE_LEGACY_SAVE_BYTES||word(raw+116)!=576||word(raw+120)>1||word(raw+124)||(!word(raw+120)&&!zero(raw+MW_CAREER_PROFILE_LEGACY_SAVE_BYTES,576)))return false;
    if(!word(raw+44)&&!zero(raw+2176,1024))return false;
    MwCareerProfile *s=calloc(1,sizeof(*s));if(!s)return false;
    s->rivals_crc=word(raw+72);s->challenge_inbox=word(raw+76);s->challenge_read=word(raw+80);
    s->series_crc=word(raw+84);s->pending_event=word(raw+88);s->pending_activity=word(raw+92);s->pending_run=(uint64_t)word(raw+96)|((uint64_t)word(raw+100)<<32);s->pending_context=word(raw+104);s->finished_placing=word(raw+108);
    s->generation=(uint64_t)word(raw+32)|((uint64_t)word(raw+36)<<32);s->source_prng=word(raw+40);s->rewards_present=!!word(raw+44);
    if(!legacy&&word(raw+120)){
        const unsigned char *bank=raw+MW_CAREER_PROFILE_LEGACY_SAVE_BYTES;
        if(memcmp(bank,"NUB1",4)||word(bank+4)!=1||word(bank+8)!=576||word(bank+12)!=crc(bank+16,560)||word(bank+28)>1||!zero(bank+545,31)){free(s);return false;}
        s->unlocks_present=true;s->unlocks.initialized=true;s->unlock_initial_pending=!!word(bank+28);
        s->unlock_baseline_crc=word(bank+16);s->unlock_awards_crc=word(bank+20);s->unlock_entered_mask=word(bank+24);
        memcpy(s->unlocks.records,bank+32,456);memcpy(s->unlocks.maximum,bank+488,57);
    }
    bool ok=mw_career_ledger_load(&s->ledger,p->progression,alias,raw+128,2048)&&
        (!s->rewards_present||mw_career_rewards_load(&s->rewards,p->garage.rewards,alias,raw+2176,1024))&&
        mw_career_garage_load(&s->garage,&p->garage,alias,raw+3200,19328)&&mw_career_profile_valid(s,p);
    if(ok)*out=*s;
    free(s);return ok;
}
