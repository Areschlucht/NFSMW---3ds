#include "mw_career_profile.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Source/media/rank/bounty notifications below are explicit host fixtures.
   This tests real ownership/save composition, not an emulator playthrough. */
static MwCareerProfile current,trial,loaded,offer_before,full,before,sentinel;
static unsigned char encoded[MW_CAREER_PROFILE_SAVE_BYTES],again[MW_CAREER_PROFILE_SAVE_BYTES],bad[MW_CAREER_PROFILE_SAVE_BYTES];
static unsigned char legacy_encoded[MW_CAREER_PROFILE_LEGACY_SAVE_BYTES];
static unsigned char v2_encoded[MW_CAREER_PROFILE_V2_SAVE_BYTES];
static MwCareerProfile purchase_current,purchase_trial,purchase_loaded,purchase_sentinel;
static MwPerformanceProfile prepared,prepared_sentinel,assembled;
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static void put(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));}
static void *read_file(const char *path,size_t *bytes){FILE *f=fopen(path,"rb");assert(f&&fseek(f,0,SEEK_END)==0);long n=ftell(f);assert(n>0);rewind(f);void *data=malloc((size_t)n);assert(data&&fread(data,1,(size_t)n,f)==(size_t)n&&fclose(f)==0);*bytes=(size_t)n;return data;}
static void media(MwCareer *s,const MwCareerPack *p){
    for(unsigned n=0;n<4&&(s->phase==MW_CAREER_INTRO_MOVIE||s->phase==MW_CAREER_INTRO_NIS||s->phase==MW_CAREER_OUTRO_NIS||s->phase==MW_CAREER_OUTRO_MOVIE);n++)assert(mw_career_media_finished(s,p));
}
static MwCareer first_purchase(const MwCareerPack *p){
    MwCareer s;assert(mw_career_start(&s,p,71));media(&s,p);
    assert(s.phase==MW_CAREER_RACING&&mw_career_trigger_enter(&s,p,0x40caf8c1)&&mw_career_call_started(&s));
    assert(mw_career_tick(&s,p,11000000)&&s.step==1);
    for(unsigned i=1;i<=3;i++){
        media(&s,p);MwCareerStage stage;assert(s.phase==MW_CAREER_RACING&&mw_career_stage(p,i,&stage));
        assert(mw_career_race_result(&s,p,stage.event,true)&&s.phase==MW_CAREER_POST_RACE&&mw_career_outro_ready(&s,p));media(&s,p);
    }
    assert(s.step==4);media(&s,p);
    assert(s.phase==MW_CAREER_RACING&&mw_career_trigger_enter(&s,p,0xf73bbbcb)&&mw_career_engine_blown(&s)&&mw_career_tick(&s,p,1000000));media(&s,p);
    assert(s.phase==MW_CAREER_CAR_CHOICE&&s.cash==30000);
    assert(mw_career_select_car(&s,p,0x5a784095)&&mw_career_purchase(&s,p)&&s.phase==MW_CAREER_FREE_ROAM&&s.cash==4000);
    return s;
}
static void roundtrip(const MwCareerProfile *s,const MwCareerProfileSources *p){
    assert(mw_career_profile_valid(s,p)&&mw_career_profile_save(s,p,encoded,sizeof(encoded)));
    assert(mw_career_profile_load(&loaded,p,s->ledger.alias_id,encoded,sizeof(encoded)));
    assert(mw_career_profile_save(&loaded,p,again,sizeof(again))&&!memcmp(encoded,again,sizeof(encoded)));
}
static void publish(const MwCareerProfileSources *p){assert(trial.generation==current.generation+1);roundtrip(&trial,p);current=loaded;}
static MwCareerLedgerResult finish(const MwCareerProfileSources *p,uint32_t event,unsigned placing){
    assert(mw_career_profile_cancel_race(&current,p,&trial));publish(p);uint64_t run;
    assert(mw_career_profile_begin_race(&current,p,event,&trial,&run));publish(p);
    before=current;MwCareerLedgerResult r;
    assert(mw_career_profile_finish_race(&current,p,run,event,placing,0,2,&trial,&r));publish(p);
    memset(&sentinel,0x5a,sizeof(sentinel));full=sentinel;
    assert(!mw_career_profile_finish_race(&current,p,run,event,placing,0,2,&sentinel,&r)&&!memcmp(&sentinel,&full,sizeof(full)));
    return r;
}
static unsigned find(const MwCareerRewardState *s,unsigned type){for(unsigned i=0;i<6;i++)if(s->cards[i].type==type)return i;assert(0);return 0;}
static void fix_section(unsigned offset,unsigned bytes){put(bad+offset+12,crc(bad+offset+16,bytes-16));put(bad+12,crc(bad+16,sizeof(bad)-16));}
static void reject(const MwCareerProfileSources *p){assert(!mw_career_profile_load(&sentinel,p,71,bad,sizeof(bad))&&!memcmp(&sentinel,&full,sizeof(full)));}
static void legacy_copy(void){
    memcpy(legacy_encoded,encoded,sizeof(legacy_encoded));put(legacy_encoded+4,1);put(legacy_encoded+8,sizeof(legacy_encoded));
    memset(legacy_encoded+112,0,16);put(legacy_encoded+12,crc(legacy_encoded+16,sizeof(legacy_encoded)-16));
}
static void v2_copy(void){
    memcpy(v2_encoded,encoded,sizeof(v2_encoded));put(v2_encoded+4,2);put(v2_encoded+8,sizeof(v2_encoded));
    put(v2_encoded+116,576);put(v2_encoded+124,0);put(v2_encoded+12,crc(v2_encoded+16,sizeof(v2_encoded)-16));
}
static void performance_transactions(const MwCareerProfileSources *p){
    purchase_current=current;assert(current.performance_present&&current.performance_car_mask==1);
    assert(mw_career_profile_performance(&current,p,0,&assembled));
    for(unsigned type=0;type<7;type++)assert(assembled.levels[type]==0);
    MwCareerPerformanceQuote quote;unsigned selected=7,locked=7;
    for(unsigned type=0;type<7;type++){
        if(mw_career_profile_performance_quote(&current,p,0,type,1,&quote)){
            if(quote.unlocked&&quote.cost&&quote.cost<=current.ledger.cash&&selected==7)selected=type;
            if(!quote.unlocked)locked=type;
        }
    }
    assert(selected<7&&locked<7&&mw_career_profile_performance_quote(&current,p,0,selected,1,&quote));
    uint32_t cost=quote.cost,levels[7]={0};levels[selected]=1;
    assert(mw_career_profile_buy_performance(&current,p,0,selected,1,&purchase_trial,&prepared));
    assert(current.ledger.cash==purchase_current.ledger.cash&&purchase_trial.ledger.cash==current.ledger.cash-cost&&purchase_trial.generation==current.generation+1);
    assert(purchase_trial.performance_levels[0][selected]==1&&prepared.physical_key==quote.physical_key);
    assert(mw_performance_bank_assemble(p->performance,quote.physical_key,levels,&assembled)&&!memcmp(&assembled,&prepared,sizeof(assembled)));
    assert(mw_career_profile_save(&purchase_trial,p,encoded,sizeof(encoded))&&mw_career_profile_load(&purchase_loaded,p,71,encoded,sizeof(encoded)));
    assert(purchase_loaded.performance_levels[0][selected]==1&&purchase_loaded.ledger.cash==current.ledger.cash-cost);
    assert(mw_career_profile_performance(&purchase_loaded,p,0,&assembled)&&!memcmp(&prepared,&assembled,sizeof(prepared)));
    /* A loaded version2 bank remains known, while missing performance history
       stays absent and is not silently turned into a stock installation. */
    v2_copy();assert(mw_career_profile_load(&purchase_loaded,p,71,v2_encoded,sizeof(v2_encoded))&&purchase_loaded.unlocks_present&&!purchase_loaded.performance_present);
    assert(!mw_career_profile_performance_quote(&purchase_loaded,p,0,selected,1,&quote));
    assert(mw_career_profile_save(&purchase_loaded,p,again,sizeof(again))&&mw_career_profile_load(&purchase_loaded,p,71,again,sizeof(again))&&!purchase_loaded.performance_present);
    memset(&purchase_sentinel,0x5a,sizeof(purchase_sentinel));memset(&prepared_sentinel,0x5a,sizeof(prepared_sentinel));
    /* Insufficient/signed-invalid wallet, locked package, stock0, duplicate
       purchase and unowned/preset car reject both logical and physical output. */
    purchase_current=current;purchase_current.ledger.cash=cost-1;
    assert(!mw_career_profile_buy_performance(&purchase_current,p,0,selected,1,&purchase_sentinel,&prepared_sentinel));
    purchase_current.ledger.cash=0x80000000u;
    assert(!mw_career_profile_buy_performance(&purchase_current,p,0,selected,1,&purchase_sentinel,&prepared_sentinel));
    assert(!mw_career_profile_buy_performance(&current,p,0,locked,1,&purchase_sentinel,&prepared_sentinel));
    assert(!mw_career_profile_buy_performance(&current,p,0,selected,0,&purchase_sentinel,&prepared_sentinel));
    assert(!mw_career_profile_buy_performance(&purchase_trial,p,0,selected,1,&purchase_sentinel,&prepared_sentinel));
    assert(!mw_career_profile_buy_performance(&current,p,24,selected,1,&purchase_sentinel,&prepared_sentinel));
    for(size_t i=0;i<sizeof(purchase_sentinel);i++)assert(((unsigned char *)&purchase_sentinel)[i]==0x5a);
    for(size_t i=0;i<sizeof(prepared_sentinel);i++)assert(((unsigned char *)&prepared_sentinel)[i]==0x5a);
    /* Exact affordability, failed outer save and reloading the old profile
       never publish half an installation or half a debit. */
    purchase_current=current;purchase_current.ledger.cash=cost;
    assert(mw_career_profile_buy_performance(&purchase_current,p,0,selected,1,&purchase_trial,&prepared)&&purchase_trial.ledger.cash==0);
    assert(!mw_career_profile_save(&purchase_trial,p,bad,sizeof(bad)-1));
    roundtrip(&current,p);assert(!loaded.performance_levels[0][selected]&&loaded.ledger.cash==current.ledger.cash);
}
int main(int argc,char **argv){
    assert(argc==12);size_t nfc_bytes,ncp_bytes,nrp_bytes,nvc_bytes,ncb_bytes,nch_bytes,nsb_bytes,nsa_bytes,nsp_bytes,nup_bytes,npb_bytes;
    void *nsp=read_file(argv[9],&nsp_bytes),*nup=read_file(argv[10],&nup_bytes),*npb=read_file(argv[11],&npb_bytes);
    MwShopPrices prices;MwUpgradeParts parts;MwPerformanceBank performance;
    assert(mw_shop_prices_open(&prices,nsp,nsp_bytes)&&mw_upgrade_parts_open(&parts,nup,nup_bytes)&&mw_performance_bank_open(&performance,npb,npb_bytes));
    void *nsb=read_file(argv[7],&nsb_bytes),*nsa=read_file(argv[8],&nsa_bytes);MwShopBaseline baseline;MwShopAwards awards;
    assert(mw_shop_baseline_open(&baseline,nsb,nsb_bytes)&&mw_shop_awards_open(&awards,nsa,nsa_bytes));
    void *nch=read_file(argv[6],&nch_bytes);MwCareerSeriesPack series;assert(mw_career_series_open(&series,nch,nch_bytes));
    void *ncb=read_file(argv[5],&ncb_bytes);MwCareerRivalsPack rivals;assert(mw_career_rivals_open(&rivals,ncb,ncb_bytes));
    void *nfc=read_file(argv[1],&nfc_bytes),*ncp=read_file(argv[2],&ncp_bytes),*nrp=read_file(argv[3],&nrp_bytes),*nvc=read_file(argv[4],&nvc_bytes);
    MwCareerPack opening_pack;MwCareerProgressionPack progression;MwCareerRewardsPack rewards;MwVehicleCatalog catalog;
    assert(mw_career_pack_open(&opening_pack,nfc,nfc_bytes)&&mw_career_progression_open(&progression,ncp,ncp_bytes)&&mw_career_rewards_pack_open(&rewards,nrp,nrp_bytes)&&mw_vehicle_catalog_open(&catalog,nvc,nvc_bytes));
    MwCareerProfileSources sources={.garage={&opening_pack,&catalog,&rewards},.progression=&progression,.series=&series,.rivals=&rivals,.baseline=&baseline,.awards=&awards,.prices=&prices,.upgrade_parts=&parts,.performance=&performance};
    MwCareer opening=first_purchase(&opening_pack);unsigned char old_opening[128],unchanged_opening[128];assert(mw_career_save(&opening,&opening_pack,old_opening,sizeof(old_opening)));
    assert(mw_career_profile_start(&current,&sources,&opening,1,0x12345678));roundtrip(&current,&sources);
    assert(current.ledger.cash==4000&&current.ledger.current_bin==15&&current.garage.count==1&&current.garage.selected==0);
    assert(current.unlocks_present&&current.unlock_initial_pending&&!current.unlock_entered_mask&&current.unlocks.initialized);
    uint64_t blocked_run=0;assert(!mw_career_profile_begin_race(&current,&sources,0x8005864a,&trial,&blocked_run));
    /* Historical NPS1 zero-padding files remain readable without a new inbox
       source packet; they are not rewritten or reset during this check. */
    MwCareerProfileSources legacy_sources=sources;legacy_sources.rivals=NULL;legacy_sources.series=NULL;legacy_sources.baseline=NULL;legacy_sources.awards=NULL;
    legacy_copy();assert(mw_career_profile_load(&loaded,&legacy_sources,71,legacy_encoded,sizeof(legacy_encoded))&&!loaded.challenge_inbox&&!loaded.unlocks_present&&!loaded.unlock_initial_pending);
    assert(mw_career_profile_valid(&loaded,&sources));
    assert(!mw_career_profile_enter_initial_bin(&loaded,&sources,&trial));
    assert(mw_career_profile_save(&loaded,&sources,again,sizeof(again))&&mw_career_profile_load(&loaded,&sources,71,again,sizeof(again))&&!loaded.unlocks_present);
    /* A fresh source-owned bank follows actual initial biography construction;
       merely buying a car or reloading a profile does not award bin15 parts. */
    assert(mw_career_profile_enter_initial_bin(&current,&sources,&trial));publish(&sources);
    assert(!current.unlock_initial_pending&&current.unlock_entered_mask==(1u<<14));
    MwShopUnlockBank expected;mw_shop_unlock_default(&expected);assert(mw_shop_baseline_apply_parts(&baseline,&awards,15,&expected,&expected));
    assert(!memcmp(expected.records,current.unlocks.records,sizeof(expected.records))&&!memcmp(expected.maximum,current.unlocks.maximum,sizeof(expected.maximum)));
    assert(!mw_career_profile_enter_initial_bin(&current,&sources,&trial));
    trial=current;
    assert(mw_impound_event(&trial,MW_IMPOUND_BUST));
    for(unsigned i=0;i<3;i++)assert(mw_impound_event(&trial,MW_IMPOUND_ESCAPE));
    assert(!mw_impound_strikes(&trial,0));
    for(unsigned i=0;i<3;i++)assert(mw_impound_event(&trial,MW_IMPOUND_BUST));
    roundtrip(&trial,&sources);
    assert(mw_impound_locked(&loaded,0)&&!mw_impound_event(&loaded,MW_IMPOUND_BUST));
    assert(!mw_career_profile_begin_race(&loaded,&sources,0x8005864a,&trial,&blocked_run));
    MwReleaseQuote release;
    assert(mw_impound_quote(&loaded,0,&release)&&!release.marker);
    assert(mw_impound_release(&loaded,&sources,0,&trial));
    assert(!mw_impound_locked(&trial,0)&&trial.ledger.cash+release.fee==current.ledger.cash);
    roundtrip(&trial,&sources);
    performance_transactions(&sources);
    MwCareerGarageCar car;uint32_t handle;
    assert(mw_career_garage_get(&current.garage,0,&car)&&car.kind==MW_GARAGE_FACTORY&&!strcmp(car.car.model,"COBALTSS")&&car.frontend_key==opening.owned_car&&car.filter_bits==0x000f0002);
    assert(!mw_career_garage_get(&current.garage,1,&car));
    assert(mw_career_garage_nth(&current.garage,0,&handle,&car)&&handle==0);
    assert(!mw_career_profile_rival_unlocked(&current,&sources,&trial));
    MwCareerLedgerResult r=finish(&sources,0x8005864a,2);assert(current.ledger.cash==4000&&!r.first_event_win&&!r.cash_awarded);
    r=finish(&sources,0x8005864a,1);assert(current.ledger.cash==5500&&r.first_event_win);
    r=finish(&sources,0x8005864a,1);assert(current.ledger.cash==7000&&!r.first_event_win);
    r=finish(&sources,0xfb37e4ed,1);r=finish(&sources,0x96b4a884,1);assert(current.ledger.cash==10000);
    MwCareerLedgerSummary summary;assert(mw_career_ledger_summary(&current.ledger,&progression,15,&summary)&&summary.unique_world_wins==3&&!summary.rival_ready);
    /* Authoritative source producer fixture; no gameplay fallback creates this. */
    assert(mw_career_profile_source_progress(&current,&sources,15,3,20000,&trial));publish(&sources);
    assert(mw_career_profile_deliver_challenge(&current,&sources,&trial));publish(&sources);
    assert(current.challenge_inbox==(1u<<14)&&!current.challenge_read&&current.rivals_crc==rivals.crc);
    assert(!mw_career_profile_deliver_challenge(&current,&sources,&trial));
    MwCareerRival rival;assert(mw_career_rivals_get(&rivals,15,&rival)&&rival.sms_id==20&&!strcmp(rival.text[MW_RIVAL_AKA],"Sonny"));
    char lines[6][40];bool last=false;unsigned pages=0;
    do{assert(mw_career_rivals_text_page(rival.text[MW_RIVAL_SMS_BODY],pages++,lines,&last));}while(!last);
    assert(pages>0&&pages<8);
    assert(mw_career_profile_read_challenge(&current,&sources,15,&trial));publish(&sources);assert(current.challenge_read==current.challenge_inbox);
    r=finish(&sources,0xdcb04c3e,1);assert(!r.bin_done&&!current.rewards_present);
    uint64_t completed_first=current.ledger.active_run;
    assert(current.finished_placing==1&&mw_career_profile_queue_done(&current,&sources,true,false,false,&trial));publish(&sources);
    assert(current.pending_event==0xdcb04c3e&&current.pending_activity==0x5a736888&&current.pending_run==completed_first&&current.ledger.cash==10000);
    MwCareerSeriesTransition plan;assert(mw_career_profile_pending_transition(&current,&sources,&plan)&&plan.commands[3].action==MW_SERIES_RUN_ACTIVITY&&plan.running_postrace&&plan.running_postrace_written);
    assert(!mw_career_profile_queue_done(&current,&sources,true,false,false,&trial));
    roundtrip(&current,&sources);memset(&sentinel,0x5a,sizeof(sentinel));full=sentinel;
    const unsigned chain_offsets[]={84,88,92,96,104,108};
    const uint32_t chain_values[]={current.series_crc^1u,0x5a736888,0xdcb04c3e,(uint32_t)completed_first+1u,0,65};
    for(unsigned i=0;i<6;i++){
        memcpy(bad,encoded,sizeof(bad));put(bad+chain_offsets[i],chain_values[i]);put(bad+12,crc(bad+16,sizeof(bad)-16));reject(&sources);
    }
    /* Failed world/actor/provider admission never calls begin_race: reload the
       saved queue and its source nonce/result/prize remain exactly intact. */
    before=current;roundtrip(&current,&sources);current=loaded;
    assert(!memcmp(&before,&current,sizeof(current))&&current.pending_activity==0x5a736888);
    assert(!mw_career_profile_cancel_race(&current,&sources,&trial)&&!mw_career_profile_acknowledge_roam(&current,&sources,&trial));
    uint64_t wrong_run;
    assert(!mw_career_profile_begin_race(&current,&sources,0xdcb04c3e,&trial,&wrong_run));
    /* A prospective successful source admission is not published until its
       combined save succeeds. Simulated failed save keeps the OLD queue. */
    assert(mw_career_profile_begin_race(&current,&sources,0x5a736888,&trial,&wrong_run));
    assert(!trial.pending_event&&trial.ledger.active_event==0x5a736888&&trial.ledger.active_run>completed_first);
    assert(!mw_career_profile_save(&trial,&sources,bad,sizeof(bad)-1));
    roundtrip(&current,&sources);current=loaded;assert(current.pending_run==completed_first&&current.ledger.cash==10000);
    assert(mw_career_profile_begin_race(&current,&sources,0x5a736888,&trial,&wrong_run));publish(&sources);
    assert(!current.pending_event&&!current.finished_placing);
    assert(mw_career_profile_finish_race(&current,&sources,wrong_run,0x5a736888,1,0,2,&trial,&r));publish(&sources);
    assert(r.bin_done&&current.rewards_present&&current.ledger.phase==MW_LEDGER_RIVAL_DONE&&current.ledger.cash==15000);
    assert(mw_career_profile_queue_done(&current,&sources,true,false,false,&trial));publish(&sources);
    assert(!current.pending_activity&&mw_career_profile_pending_transition(&current,&sources,&plan)&&plan.commands[3].action==MW_SERIES_SET_ROAMING);
    assert(mw_career_profile_acknowledge_roam(&current,&sources,&trial));publish(&sources);
    assert(!current.pending_event&&!current.ledger.active_run&&!current.finished_placing);
    assert(current.rewards.defeated_bin==15&&!current.rewards.selected_mask&&current.source_prng==current.rewards.prng_after);
    assert(mw_career_profile_accept_rival_done(&current,&sources,&trial));publish(&sources);
    assert(current.ledger.current_bin==14&&current.ledger.phase==MW_LEDGER_MARKERS);offer_before=current;
    assert(current.unlock_entered_mask==((1u<<14)|(1u<<13)));
    assert(mw_shop_baseline_apply_parts(&baseline,&awards,14,&expected,&expected));
    assert(!memcmp(expected.records,current.unlocks.records,sizeof(expected.records)));
    assert(!mw_career_profile_flow_finished(&current,&sources,true,&trial)&&!mw_career_profile_confirm_rewards(&current,&sources,true,&trial));
    /* An explicit source-owned fixture tests the original25-car admission cap. */
    full=offer_before;for(unsigned i=1;i<25;i++)full.garage.cars[i]=full.garage.cars[0];full.garage.count=25;
    assert(mw_career_profile_valid(&full,&sources));MwCareerRewardCommand command;
    memset(&sentinel,0x5a,sizeof(sentinel));before=sentinel;
    assert(!mw_career_profile_claim_reward(&full,&sources,find(&full.rewards,18),&sentinel,&command)&&!memcmp(&sentinel,&before,sizeof(before))&&!full.rewards.selected_mask);
    unsigned pink=find(&current.rewards,18),cash=find(&current.rewards,19);
    assert(mw_career_profile_claim_reward(&current,&sources,pink,&trial,&command));assert(command.effect==MW_REWARD_EFFECT_CAR);publish(&sources);
    assert(current.garage.count==2&&current.garage.selected==0&&current.ledger.cash==15000&&current.rewards.selected_mask==(1u<<pink));
    assert(mw_career_garage_get(&current.garage,1,&car)&&car.kind==MW_GARAGE_RIVAL_PRESET&&!strcmp(car.car.model,"GTI")&&!strcmp(car.car.preset,"BL15")&&car.filter_bits==0x000f0042&&car.preset_handle==0x136253);
    MwCareerRewardCar original;assert(mw_career_rewards_car(&rewards,15,&original));assert(!memcmp(car.car.parts,original.parts,sizeof(original.parts))&&!memcmp(car.car.upgrade_levels,original.upgrade_levels,sizeof(original.upgrade_levels)));
    before=current;assert(!mw_career_profile_claim_reward(&current,&sources,pink,&trial,&command)&&!memcmp(&current,&before,sizeof(before)));
    assert(!mw_career_profile_confirm_rewards(&current,&sources,true,&trial));
    assert(mw_career_profile_claim_reward(&current,&sources,cash,&trial,&command));assert(command.effect==MW_REWARD_EFFECT_CASH&&command.value==10000);publish(&sources);
    assert(current.ledger.cash==25000&&mw_career_rewards_ready_to_confirm(&current.rewards)&&!mw_career_rewards_done(&current.rewards));
    assert(!mw_career_profile_claim_reward(&current,&sources,cash,&trial,&command));
    assert(mw_career_profile_confirm_rewards(&current,&sources,true,&trial));publish(&sources);
    assert(current.rewards.confirmed&&current.ledger.phase==MW_LEDGER_AUTOSAVE);
    for(unsigned i=0;i<4;i++){assert(mw_career_profile_flow_finished(&current,&sources,true,&trial));publish(&sources);}
    assert(current.ledger.phase==MW_LEDGER_ROAM&&current.ledger.current_bin==14);
    assert(mw_career_profile_select_car(&current,&sources,1,&trial));publish(&sources);
    assert(current.garage.selected==1&&current.garage.count==2);
    MwCareerBin bin;MwCareerProgressionRace race;uint64_t run;
    assert(mw_career_progression_bin(&progression,14,&bin)&&mw_career_progression_race(&progression,14,2,0,&race));
    assert(mw_career_profile_begin_race(&current,&sources,race.key,&trial,&run));publish(&sources);
    /* Actual unfinished quit supplies Abandoned, preserves old source context
       write semantics and never chains or fabricates a result/win. */
    before=current;
    assert(mw_career_profile_queue_done(&current,&sources,true,true,true,&trial));publish(&sources);
    assert(mw_career_profile_pending_transition(&current,&sources,&plan)&&!plan.running_postrace_written&&plan.running_postrace&&plan.commands[3].action==MW_SERIES_SET_ROAMING&&!current.pending_activity&&!current.ledger.result_finished);
    roundtrip(&current,&sources);current=loaded;
    assert(mw_career_profile_acknowledge_roam(&current,&sources,&trial));publish(&sources);
    assert(current.ledger.cash==before.ledger.cash&&current.ledger.won_count==before.ledger.won_count);
    assert(mw_career_profile_begin_race(&current,&sources,race.key,&trial,&run));publish(&sources);
    assert(!mw_career_profile_select_car(&current,&sources,0,&trial));
    assert(mw_career_profile_cancel_race(&current,&sources,&trial));publish(&sources);
    assert(mw_career_profile_select_car(&current,&sources,0,&trial));publish(&sources);
    assert(mw_career_save(&opening,&opening_pack,unchanged_opening,sizeof(unchanged_opening))&&!memcmp(old_opening,unchanged_opening,sizeof(old_opening)));
    roundtrip(&current,&sources);memset(&sentinel,0x5a,sizeof(sentinel));full=sentinel;
    assert(!mw_career_profile_load(&sentinel,&sources,72,encoded,sizeof(encoded))&&!memcmp(&sentinel,&full,sizeof(full)));
    for(unsigned i=0;i<sizeof(encoded);i+=31){memcpy(bad,encoded,sizeof(bad));bad[i]^=1;reject(&sources);}
    const unsigned lengths[]={0,128,2176,3200,22527,22528,23103,23104,23551};
    for(unsigned i=0;i<sizeof(lengths)/sizeof(*lengths);i++)assert(!mw_career_profile_load(&sentinel,&sources,71,encoded,lengths[i])&&!memcmp(&sentinel,&full,sizeof(full)));
    /* Fully recomputed outer CRC cannot invent a read message/unlocked bin. */
    memcpy(bad,encoded,sizeof(bad));put(bad+80,current.challenge_read|1u);put(bad+12,crc(bad+16,sizeof(bad)-16));reject(&sources);
    memcpy(bad,encoded,sizeof(bad));put(bad+76,current.challenge_inbox|1u);put(bad+12,crc(bad+16,sizeof(bad)-16));reject(&sources);
    memcpy(bad,encoded,sizeof(bad));put(bad+72,current.rivals_crc^1u);put(bad+12,crc(bad+16,sizeof(bad)-16));reject(&sources);
    /* Fully recomputed CRCs cannot turn a lost/mutated preset into ownership. */
    memcpy(bad,encoded,sizeof(bad));bad[3200+128+768+120]^=1;fix_section(3200,19328);reject(&sources);
    memcpy(bad,encoded,sizeof(bad));put(bad+3200+128+768+676+4*4,0);fix_section(3200,19328);reject(&sources);
    memcpy(bad,encoded,sizeof(bad));put(bad+2176+40,current.rewards.selected_mask&~(1u<<pink));fix_section(2176,1024);reject(&sources);
    memcpy(bad,encoded,sizeof(bad));memset(bad+3200+128+768,0,768);put(bad+3200+20,1);fix_section(3200,19328);reject(&sources);
    memcpy(bad,encoded,sizeof(bad));put(bad+128+52,MW_LEDGER_MARKERS);put(bad+128+56,14);fix_section(128,2048);reject(&sources);
    memcpy(bad,encoded,sizeof(bad));put(bad+32,0);put(bad+36,0);put(bad+12,crc(bad+16,sizeof(bad)-16));reject(&sources);
    memcpy(bad,encoded,sizeof(bad));put(bad+44,0);put(bad+12,crc(bad+16,sizeof(bad)-16));reject(&sources);
    /* Repaired CRCs cannot invent bank values, consumed commands or source
       identities. The profile validates its explicitly recorded bank history. */
    const unsigned unlock_offsets[]={16,20,24,28,32,488};
    for(unsigned i=0;i<sizeof(unlock_offsets)/sizeof(*unlock_offsets);i++){
        memcpy(bad,encoded,sizeof(bad));bad[MW_CAREER_PROFILE_LEGACY_SAVE_BYTES+unlock_offsets[i]]^=1;
        fix_section(MW_CAREER_PROFILE_LEGACY_SAVE_BYTES,576);reject(&sources);
    }
    memcpy(bad,encoded,sizeof(bad));put(bad+120,0);put(bad+12,crc(bad+16,sizeof(bad)-16));reject(&sources);
    const unsigned installed_offsets[]={16,20,24,28,32,39};
    for(unsigned i=0;i<sizeof(installed_offsets)/sizeof(*installed_offsets);i++){
        memcpy(bad,encoded,sizeof(bad));bad[MW_CAREER_PROFILE_V2_SAVE_BYTES+installed_offsets[i]]^=0x80;
        fix_section(MW_CAREER_PROFILE_V2_SAVE_BYTES,448);reject(&sources);
    }
    memcpy(bad,encoded,sizeof(bad));put(bad+124,0);put(bad+12,crc(bad+16,sizeof(bad)-16));reject(&sources);
    /* A late legacy save remains usable with unknown bank history; it is not
       reconstructed from the saved bin or sorted won-event list. */
    legacy_copy();assert(mw_career_profile_load(&loaded,&sources,71,legacy_encoded,sizeof(legacy_encoded))&&!loaded.unlocks_present);
    assert(loaded.ledger.current_bin==14&&loaded.ledger.cash==current.ledger.cash&&loaded.ledger.won_count==current.ledger.won_count);
    /* Immutable before is preserved until a complete serialized trial is
       accepted. Reloading its old file contains neither half of a new claim. */
    assert(mw_career_profile_save(&offer_before,&sources,bad,sizeof(bad))&&mw_career_profile_load(&loaded,&sources,71,bad,sizeof(bad)));
    assert(loaded.garage.count==1&&loaded.ledger.cash==15000&&!loaded.rewards.selected_mask);
    free(nfc);free(ncp);free(nrp);free(nvc);free(ncb);free(nch);free(nsb);free(nsa);free(nsp);free(nup);free(npb);
    puts("career profile: opening purchase, source race/reward flow, full preset ownership+cash once, combined Alias save, capacity and cross-component rollback PASS");return 0;
}
