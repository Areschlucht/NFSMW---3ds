#include "mw_career_ledger.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static void put(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static void roundtrip(const MwCareerLedger *s,const MwCareerProgressionPack *p){
    unsigned char bytes[MW_CAREER_LEDGER_SAVE_BYTES];MwCareerLedger copy={0};
    assert(mw_career_ledger_save(s,p,bytes,sizeof(bytes)));
    assert(mw_career_ledger_load(&copy,p,s->alias_id,bytes,sizeof(bytes)));
    assert(!memcmp(s,&copy,sizeof(copy)));
}
static MwCareerLedgerResult result(MwCareerLedger *s,const MwCareerProgressionPack *p,uint32_t event,unsigned placing){
    assert(mw_career_ledger_cancel_race(s));uint64_t run;
    assert(mw_career_ledger_begin_race(s,p,event,&run));roundtrip(s,p);
    MwCareerLedgerResult r;assert(mw_career_ledger_finish_race(s,p,run,event,placing,0,2,&r));
    MwCareerLedger saved=*s;assert(!mw_career_ledger_finish_race(s,p,run,event,placing,0,2,&r));assert(!memcmp(s,&saved,sizeof(saved)));roundtrip(s,p);return r;
}
int main(int argc,char **argv){
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);unsigned char raw[65536];size_t bytes=fread(raw,1,sizeof(raw),f);assert(!ferror(f)&&fclose(f)==0);
    MwCareerProgressionPack p;assert(mw_career_progression_open(&p,raw,bytes));
    MwCareerLedger s;assert(mw_career_ledger_start(&s,&p,123,1000,2));roundtrip(&s,&p);
    assert(s.current_bin==15&&s.cash==1000);
    MwCareerLedgerSummary summary;assert(mw_career_ledger_summary(&s,&p,15,&summary)&&!summary.unique_world_wins&&!summary.rival_ready);
    assert(!mw_career_ledger_event_available(&s,&p,0xdcb04c3e));
    MwCareerLedger saved=s;uint64_t run;
    assert(!mw_career_ledger_begin_race(&s,&p,0xdcb04c3e,&run)&&!memcmp(&s,&saved,sizeof(s)));
    MwCareerLedgerResult r=result(&s,&p,0x8005864a,2);assert(r.cash_awarded==0&&s.cash==1000);
    r=result(&s,&p,0x8005864a,1);assert(r.cash_awarded==1500&&r.first_event_win&&s.cash==2500);
    r=result(&s,&p,0x8005864a,1);assert(r.cash_awarded==1500&&!r.first_event_win&&s.cash==4000);
    assert(mw_career_ledger_summary(&s,&p,15,&summary)&&summary.unique_world_wins==1&&!summary.rival_ready);
    r=result(&s,&p,0xfb37e4ed,1);r=result(&s,&p,0x96b4a884,1);
    assert(mw_career_ledger_summary(&s,&p,15,&summary)&&summary.unique_world_wins==3&&!summary.rival_ready);
    assert(!mw_career_ledger_rival_unlocked(&s,&p));
    assert(mw_career_ledger_source_progress(&s,15,3,19999));assert(!mw_career_ledger_rival_unlocked(&s,&p));
    assert(mw_career_ledger_source_progress(&s,15,3,20000));assert(mw_career_ledger_summary(&s,&p,15,&summary)&&summary.rival_ready&&!summary.rival_unlocked);
    assert(mw_career_ledger_rival_unlocked(&s,&p));assert(mw_career_ledger_event_available(&s,&p,0xdcb04c3e));
    /* Source boss-placement script increments for every qualifying message,
       unlike unique WorldRaces win flags; separate valid runs may repeat. */
    r=result(&s,&p,0xdcb04c3e,1);assert(!r.bin_done);
    r=result(&s,&p,0xdcb04c3e,1);assert(r.bin_done&&s.phase==MW_LEDGER_RIVAL_DONE);
    assert(mw_career_ledger_accept_rival_done(&s,&p)&&s.current_bin==14&&s.phase==MW_LEDGER_MARKERS);roundtrip(&s,&p);
    assert(mw_career_ledger_flow_finished(&s,true)&&s.phase==MW_LEDGER_AUTOSAVE);
    assert(mw_career_ledger_flow_finished(&s,true)&&s.phase==MW_LEDGER_RIVAL_BIO);
    assert(mw_career_ledger_flow_finished(&s,true)&&s.phase==MW_LEDGER_BLACKLIST_MOVIE);
    char stem[20];assert(!strcmp(mw_career_ledger_flow_asset(&s,stem,sizeof(stem)),"blacklist_14"));
    assert(mw_career_ledger_flow_finished(&s,true)&&s.phase==MW_LEDGER_FLOW_EXIT);
    assert(mw_career_ledger_flow_finished(&s,true)&&s.phase==MW_LEDGER_ROAM);roundtrip(&s,&p);
    /* Every source-marked initial event is available in newly entered bin14. */
    MwCareerBin b;assert(mw_career_progression_bin(&p,14,&b));
    for(unsigned i=0;i<b.initial_count;i++){MwCareerProgressionRace race;assert(mw_career_progression_race(&p,14,2,i,&race));assert(mw_career_ledger_event_available(&s,&p,race.key));}
    assert(mw_career_ledger_event_available(&s,&p,0x8005864a));
    unsigned char save[MW_CAREER_LEDGER_SAVE_BYTES];assert(mw_career_ledger_save(&s,&p,save,sizeof(save)));
    MwCareerLedger sentinel;memset(&sentinel,0x5a,sizeof(sentinel));MwCareerLedger original=sentinel;
    assert(!mw_career_ledger_load(&sentinel,&p,124,save,sizeof(save))&&!memcmp(&sentinel,&original,sizeof(original)));
    for(size_t i=0;i<sizeof(save);i++){save[i]^=1;assert(!mw_career_ledger_load(&sentinel,&p,123,save,sizeof(save)));assert(!memcmp(&sentinel,&original,sizeof(original)));save[i]^=1;}
    /* Recomputed CRC must not make impossible source lifecycle state valid. */
    const unsigned bad_offsets[]={24,40,52,84,128+13*4,2044};
    const uint32_t bad_values[]={1,0x7fff,MW_LEDGER_REGION_UNLOCK,2,65536,1};
    for(unsigned i=0;i<sizeof(bad_offsets)/sizeof(*bad_offsets);i++){
        unsigned char bad[sizeof(save)];memcpy(bad,save,sizeof(bad));put(bad+bad_offsets[i],bad_values[i]);put(bad+12,crc(bad+16,sizeof(bad)-16));
        assert(!mw_career_ledger_load(&sentinel,&p,123,bad,sizeof(bad))&&!memcmp(&sentinel,&original,sizeof(original)));
    }
    /* Source once-only rap-sheet flag set before its movie submission. */
    s.current_bin=13;s.entered_mask|=1u<<12;s.flow_bin=13;s.phase=MW_LEDGER_BLACKLIST_MOVIE;s.special_flags&=~0x10u;
    assert(mw_career_ledger_flow_finished(&s,false)&&s.phase==MW_LEDGER_RAPSHEET_MOVIE&&(s.special_flags&0x10));
    assert(mw_career_ledger_flow_finished(&s,false)&&s.phase==MW_LEDGER_FLOW_EXIT);
    s.phase=MW_LEDGER_BLACKLIST_MOVIE;assert(mw_career_ledger_flow_finished(&s,false)&&s.phase==MW_LEDGER_FLOW_EXIT);
    s.phase=MW_LEDGER_MARKERS;s.current_bin=12;s.flow_bin=12;assert(mw_career_ledger_flow_finished(&s,false)&&s.phase==MW_LEDGER_REGION_UNLOCK);
    assert(mw_career_ledger_flow_finished(&s,false)&&s.phase==MW_LEDGER_RIVAL_BIO);
    puts("career ledger: repeat prizes/unique wins, source gates, boss counter, flow acknowledgments, Alias/save rollback PASS");return 0;
}
