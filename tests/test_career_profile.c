#include "mw_career_profile.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Source/media/rank/bounty notifications below are explicit host fixtures.
   This tests real ownership/save composition, not an emulator playthrough. */
static MwCareerProfile current,trial,loaded,offer_before,full,before,sentinel;
static unsigned char encoded[MW_CAREER_PROFILE_SAVE_BYTES],again[MW_CAREER_PROFILE_SAVE_BYTES],bad[MW_CAREER_PROFILE_SAVE_BYTES];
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
int main(int argc,char **argv){
    assert(argc==6);size_t nfc_bytes,ncp_bytes,nrp_bytes,nvc_bytes,ncb_bytes;
    void *ncb=read_file(argv[5],&ncb_bytes);MwCareerRivalsPack rivals;assert(mw_career_rivals_open(&rivals,ncb,ncb_bytes));
    void *nfc=read_file(argv[1],&nfc_bytes),*ncp=read_file(argv[2],&ncp_bytes),*nrp=read_file(argv[3],&nrp_bytes),*nvc=read_file(argv[4],&nvc_bytes);
    MwCareerPack opening_pack;MwCareerProgressionPack progression;MwCareerRewardsPack rewards;MwVehicleCatalog catalog;
    assert(mw_career_pack_open(&opening_pack,nfc,nfc_bytes)&&mw_career_progression_open(&progression,ncp,ncp_bytes)&&mw_career_rewards_pack_open(&rewards,nrp,nrp_bytes)&&mw_vehicle_catalog_open(&catalog,nvc,nvc_bytes));
    MwCareerProfileSources sources={.garage={&opening_pack,&catalog,&rewards},.progression=&progression,.rivals=&rivals};
    MwCareer opening=first_purchase(&opening_pack);unsigned char old_opening[128],unchanged_opening[128];assert(mw_career_save(&opening,&opening_pack,old_opening,sizeof(old_opening)));
    assert(mw_career_profile_start(&current,&sources,&opening,1,0x12345678));roundtrip(&current,&sources);
    assert(current.ledger.cash==4000&&current.ledger.current_bin==15&&current.garage.count==1&&current.garage.selected==0);
    /* Historical NPS1 zero-padding files remain readable without a new inbox
       source packet; they are not rewritten or reset during this check. */
    MwCareerProfileSources legacy_sources=sources;legacy_sources.rivals=NULL;
    assert(mw_career_profile_load(&loaded,&legacy_sources,71,encoded,sizeof(encoded))&&!loaded.challenge_inbox);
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
    r=finish(&sources,0x5a736888,1);assert(r.bin_done&&current.rewards_present&&current.ledger.phase==MW_LEDGER_RIVAL_DONE&&current.ledger.cash==15000);
    assert(current.rewards.defeated_bin==15&&!current.rewards.selected_mask&&current.source_prng==current.rewards.prng_after);
    assert(mw_career_profile_accept_rival_done(&current,&sources,&trial));publish(&sources);
    assert(current.ledger.current_bin==14&&current.ledger.phase==MW_LEDGER_MARKERS);offer_before=current;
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
    assert(!mw_career_profile_select_car(&current,&sources,0,&trial));
    assert(mw_career_profile_cancel_race(&current,&sources,&trial));publish(&sources);
    assert(mw_career_profile_select_car(&current,&sources,0,&trial));publish(&sources);
    assert(mw_career_save(&opening,&opening_pack,unchanged_opening,sizeof(unchanged_opening))&&!memcmp(old_opening,unchanged_opening,sizeof(old_opening)));
    roundtrip(&current,&sources);memset(&sentinel,0x5a,sizeof(sentinel));full=sentinel;
    assert(!mw_career_profile_load(&sentinel,&sources,72,encoded,sizeof(encoded))&&!memcmp(&sentinel,&full,sizeof(full)));
    for(unsigned i=0;i<sizeof(encoded);i+=31){memcpy(bad,encoded,sizeof(bad));bad[i]^=1;reject(&sources);}
    const unsigned lengths[]={0,128,2176,3200,22527};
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
    /* Immutable before is preserved until a complete serialized trial is
       accepted. Reloading its old file contains neither half of a new claim. */
    assert(mw_career_profile_save(&offer_before,&sources,bad,sizeof(bad))&&mw_career_profile_load(&loaded,&sources,71,bad,sizeof(bad)));
    assert(loaded.garage.count==1&&loaded.ledger.cash==15000&&!loaded.rewards.selected_mask);
    free(nfc);free(ncp);free(nrp);free(nvc);free(ncb);
    puts("career profile: opening purchase, source race/reward flow, full preset ownership+cash once, combined Alias save, capacity and cross-component rollback PASS");return 0;
}
