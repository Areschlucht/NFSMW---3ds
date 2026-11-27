#include "mw_career_ledger.h"
#include <stdio.h>
#include <string.h>
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static uint32_t bit(unsigned bin){return 1u<<(bin-1);}
static bool bound(const MwCareerLedger *s,const MwCareerProgressionPack *p){return s&&p&&p->data&&s->alias_id&&s->current_bin>=1&&s->current_bin<=15&&s->pack_crc==word(p->data+12)&&s->won_count<=MW_CAREER_LEDGER_WINS;}
static bool contains(const MwCareerLedger *s,uint32_t key){for(unsigned i=0;i<s->won_count;i++)if(s->won[i]==key)return true;return false;}
static bool listed(const MwCareerProgressionPack *p,unsigned bin,unsigned list,uint32_t key,MwCareerProgressionRace *out){
    MwCareerBin b;if(!mw_career_progression_bin(p,bin,&b))return false;
    unsigned n=list==MW_CAREER_RACES_WORLD?b.world_count:list==MW_CAREER_RACES_BOSS?b.boss_count:b.initial_count;
    for(unsigned i=0;i<n;i++){MwCareerProgressionRace r;if(!mw_career_progression_race(p,bin,list,i,&r))return false;if(r.key==key){if(out)*out=r;return true;}}
    return false;
}
static bool known_entered(const MwCareerLedger *s,const MwCareerProgressionPack *p,uint32_t key){
    for(unsigned bin=1;bin<=15;bin++)if((s->entered_mask&bit(bin))&&(listed(p,bin,MW_CAREER_RACES_WORLD,key,NULL)||listed(p,bin,MW_CAREER_RACES_BOSS,key,NULL)||listed(p,bin,MW_CAREER_RACES_INITIAL,key,NULL)))return true;
    return false;
}
bool mw_career_ledger_start(MwCareerLedger *out,const MwCareerProgressionPack *p,uint32_t alias,uint32_t cash,uint32_t flags){
    MwCareerBin b;if(!out||!alias||!p||!p->data||!mw_career_progression_bin(p,15,&b))return false;
    MwCareerLedger s={.alias_id=alias,.pack_crc=word(p->data+12),.current_bin=15,.cash=cash,.entered_mask=bit(15),.special_flags=flags};
    *out=s;return true;
}
bool mw_career_ledger_summary(const MwCareerLedger *s,const MwCareerProgressionPack *p,unsigned bin,MwCareerLedgerSummary *out){
    MwCareerBin b;if(!out||!bound(s,p)||!mw_career_progression_bin(p,bin,&b)||bin>15||!(s->entered_mask&bit(bin)))return false;
    MwCareerLedgerSummary r={.completed_challenges=s->completed_challenges[bin-1],.total_bounty=s->total_bounty,
        .required_wins=b.required_wins,.required_challenges=b.required_challenges,.required_bounty=b.required_bounty,
        .boss_placements=s->boss_placements[bin-1],.boss_count=b.boss_count,
        .rival_unlocked=!!(s->rival_unlocked_mask&bit(bin)),.bin_done=!!(s->done_mask&bit(bin))};
    for(unsigned i=0;i<b.world_count;i++){MwCareerProgressionRace race;
        if(!mw_career_progression_race(p,bin,MW_CAREER_RACES_WORLD,i,&race))return false;
        if(contains(s,race.key))r.unique_world_wins++;
    }
    r.rival_ready=mw_career_progression_rival_ready(&b,r.unique_world_wins,r.completed_challenges,r.total_bounty);
    *out=r;return true;
}
bool mw_career_ledger_event_available(const MwCareerLedger *s,const MwCareerProgressionPack *p,uint32_t event){
    if(!event||!bound(s,p)||s->phase!=MW_LEDGER_ROAM)return false;
    for(unsigned bin=1;bin<=15;bin++){
        if(!(s->entered_mask&bit(bin)))continue;
        if(listed(p,bin,MW_CAREER_RACES_INITIAL,event,NULL))return true;
        if((s->done_mask&bit(bin))&&listed(p,bin,MW_CAREER_RACES_WORLD,event,NULL))return true;
        if((s->rival_unlocked_mask&bit(bin))&&listed(p,bin,MW_CAREER_RACES_BOSS,event,NULL))return true;
    }return false;
}
bool mw_career_ledger_begin_race(MwCareerLedger *s,const MwCareerProgressionPack *p,uint32_t event,uint64_t *run){
    if(!run||!mw_career_ledger_event_available(s,p,event)||s->active_run||s->run_serial==UINT64_MAX)return false;
    s->active_run=++s->run_serial;s->active_event=event;s->result_finished=false;s->cash_latched=false;*run=s->active_run;return true;
}
bool mw_career_ledger_cancel_race(MwCareerLedger *s){
    if(!s||!s->alias_id)return false;
    s->active_run=0;s->active_event=0;s->result_finished=false;s->cash_latched=false;return true;
}
bool mw_career_ledger_finish_race(MwCareerLedger *s,const MwCareerProgressionPack *p,
    uint64_t run,uint32_t event,unsigned placing,unsigned controller,unsigned mode,MwCareerLedgerResult *out){
    if(!out||!bound(s,p)||!run||s->active_run!=run||s->active_event!=event||s->result_finished||s->cash_latched||
       s->phase!=MW_LEDGER_ROAM||!placing||placing>64||controller>1||mode!=2)return false;
    MwCareerLedger next=*s;MwCareerLedgerResult r={0};next.result_finished=true;
    if(placing==1){
        MwCareerProgressionRace race={0};bool found=false;
        for(unsigned bin=1;bin<=15&&!found;bin++){
            if(!(s->entered_mask&bit(bin)))continue;
            found=listed(p,bin,MW_CAREER_RACES_WORLD,event,&race)||listed(p,bin,MW_CAREER_RACES_BOSS,event,&race)||listed(p,bin,MW_CAREER_RACES_INITIAL,event,&race);
        }
        if(!found)return false;
        next.cash+=race.cash_value;next.cash_latched=true;r.cash_awarded=race.cash_value;
        if(!contains(s,event)){
            if(next.won_count>=MW_CAREER_LEDGER_WINS)return false;
            unsigned at=next.won_count;
            while(at&&next.won[at-1]>event){next.won[at]=next.won[at-1];at--;}
            next.won[at]=event;next.won_count++;r.first_event_win=true;
        }
        if((s->rival_unlocked_mask&bit(s->current_bin))&&listed(p,s->current_bin,MW_CAREER_RACES_BOSS,event,NULL)){
            MwCareerBin b;if(!mw_career_progression_bin(p,s->current_bin,&b)||next.boss_placements[s->current_bin-1]==UINT32_MAX)return false;
            next.boss_placements[s->current_bin-1]++;
            if(next.boss_placements[s->current_bin-1]==b.boss_count){
                next.done_mask|=bit(s->current_bin);next.phase=MW_LEDGER_RIVAL_DONE;r.bin_done=true;
            }
        }
    }
    *s=next;*out=r;return true;
}
bool mw_career_ledger_source_progress(MwCareerLedger *s,unsigned bin,uint32_t challenges,uint32_t bounty){
    if(!s||!s->alias_id||bin<1||bin>15||challenges>65535||!(s->entered_mask&bit(bin)))return false;
    s->completed_challenges[bin-1]=challenges;s->total_bounty=bounty;return true;
}
bool mw_career_ledger_source_wallet(MwCareerLedger *s,uint32_t cash){if(!s||!s->alias_id)return false;s->cash=cash;return true;}
bool mw_career_ledger_rival_unlocked(MwCareerLedger *s,const MwCareerProgressionPack *p){
    MwCareerLedgerSummary r;if(!bound(s,p)||s->phase!=MW_LEDGER_ROAM||!mw_career_ledger_summary(s,p,s->current_bin,&r)||!r.rival_ready||r.rival_unlocked)return false;
    s->rival_unlocked_mask|=bit(s->current_bin);return true;
}
bool mw_career_ledger_accept_rival_done(MwCareerLedger *s,const MwCareerProgressionPack *p){
    if(!bound(s,p)||s->phase!=MW_LEDGER_RIVAL_DONE||s->current_bin<=1||!(s->done_mask&bit(s->current_bin)))return false;
    s->current_bin--;s->entered_mask|=bit(s->current_bin);s->flow_bin=s->current_bin;s->phase=MW_LEDGER_MARKERS;
    (void)mw_career_ledger_cancel_race(s);return true;
}
bool mw_career_ledger_flow_finished(MwCareerLedger *s,bool autosave_required){
    if(!s||!s->alias_id||s->flow_bin!=s->current_bin||s->current_bin<1||s->current_bin>15)return false;
    switch(s->phase){
        case MW_LEDGER_MARKERS:s->phase=s->current_bin==8||s->current_bin==12?MW_LEDGER_REGION_UNLOCK:autosave_required?MW_LEDGER_AUTOSAVE:MW_LEDGER_RIVAL_BIO;break;
        case MW_LEDGER_REGION_UNLOCK:s->phase=autosave_required?MW_LEDGER_AUTOSAVE:MW_LEDGER_RIVAL_BIO;break;
        case MW_LEDGER_AUTOSAVE:s->phase=MW_LEDGER_RIVAL_BIO;break;
        case MW_LEDGER_RIVAL_BIO:s->phase=MW_LEDGER_BLACKLIST_MOVIE;break;
        case MW_LEDGER_BLACKLIST_MOVIE:
            if(s->current_bin==13&&!(s->special_flags&0x10u)){s->special_flags|=0x10u;s->phase=MW_LEDGER_RAPSHEET_MOVIE;}
            else s->phase=MW_LEDGER_FLOW_EXIT;
            break;
        case MW_LEDGER_RAPSHEET_MOVIE:s->phase=MW_LEDGER_FLOW_EXIT;break;
        case MW_LEDGER_FLOW_EXIT:s->phase=MW_LEDGER_ROAM;s->flow_bin=0;break;
        default:return false;
    }return true;
}
const char *mw_career_ledger_flow_asset(const MwCareerLedger *s,char *buffer,size_t bytes){
    if(!s)return NULL;
    switch(s->phase){
        case MW_LEDGER_MARKERS:return "SafeHouseMarkers.fng";
        case MW_LEDGER_REGION_UNLOCK:return "SafeHouseRegionUnlock.fng";
        case MW_LEDGER_AUTOSAVE:return "MC_Main_GC.fng";
        case MW_LEDGER_RIVAL_BIO:return "SafeHouseRivalBio.fng";
        case MW_LEDGER_BLACKLIST_MOVIE:
            if(!buffer||bytes<13||s->current_bin<1||s->current_bin>15)return NULL;
            (void)snprintf(buffer,bytes,"blacklist_%02u",(unsigned)s->current_bin);return buffer;
        case MW_LEDGER_RAPSHEET_MOVIE:return "storyfmv_rap30";
        default:return NULL;
    }
}
static bool valid(const MwCareerLedger *s,const MwCareerProgressionPack *p){
    if(!bound(s,p)||s->phase>MW_LEDGER_FLOW_EXIT||!(s->entered_mask&bit(s->current_bin))||
       (s->entered_mask&~0x7fffu)||(s->done_mask&~s->entered_mask)||(s->rival_unlocked_mask&~s->entered_mask)||
       (s->done_mask&~s->rival_unlocked_mask)||(s->cash_latched&&!s->result_finished))return false;
    uint32_t expected_entered=0x7fffu&~(bit(s->current_bin)-1u);
    if(s->entered_mask!=expected_entered||
       (s->done_mask&~bit(s->current_bin))!=(expected_entered&~bit(s->current_bin))||
       (!!(s->done_mask&bit(s->current_bin)))!=(s->phase==MW_LEDGER_RIVAL_DONE))return false;
    if(s->active_run){
        MwCareerLedger available=*s;available.phase=MW_LEDGER_ROAM;
        if(!s->active_event||s->active_run!=s->run_serial||!mw_career_ledger_event_available(&available,p,s->active_event)||
           (s->cash_latched&&!contains(s,s->active_event)))return false;
    }
    else if(s->active_event||s->cash_latched||s->result_finished)return false;
    if(s->phase>=MW_LEDGER_MARKERS){if(s->flow_bin!=s->current_bin||s->current_bin==15)return false;}
    else if(s->flow_bin)return false;
    if(s->phase==MW_LEDGER_RIVAL_DONE&&!(s->done_mask&bit(s->current_bin)))return false;
    if(s->phase==MW_LEDGER_REGION_UNLOCK&&s->current_bin!=8&&s->current_bin!=12)return false;
    if(s->phase==MW_LEDGER_RAPSHEET_MOVIE&&(s->current_bin!=13||!(s->special_flags&0x10u)))return false;
    for(unsigned i=0;i<s->won_count;i++)if(!s->won[i]||(i&&s->won[i]<=s->won[i-1])||!known_entered(s,p,s->won[i]))return false;
    for(unsigned i=s->won_count;i<MW_CAREER_LEDGER_WINS;i++)if(s->won[i])return false;
    for(unsigned i=0;i<16;i++){
        if(s->completed_challenges[i]>65535||(!(s->entered_mask&bit(i+1))&&(s->completed_challenges[i]||s->boss_placements[i]))||
           (s->boss_placements[i]&&!(s->rival_unlocked_mask&bit(i+1))))return false;
        MwCareerBin b;if(!mw_career_progression_bin(p,i+1,&b)||s->boss_placements[i]>b.boss_count)return false;
        if((s->done_mask&bit(i+1))&&s->boss_placements[i]!=b.boss_count)return false;
    }return true;
}
bool mw_career_ledger_save(const MwCareerLedger *s,const MwCareerProgressionPack *p,void *data,size_t bytes){
    if(!data||bytes!=MW_CAREER_LEDGER_SAVE_BYTES||!valid(s,p))return false;
    unsigned char raw[MW_CAREER_LEDGER_SAVE_BYTES]={0};memcpy(raw,"NCL1",4);put(raw+4,1);put(raw+8,sizeof(raw));
    uint32_t fields[]={s->alias_id,s->pack_crc,s->current_bin,s->cash,s->total_bounty,s->won_count,s->entered_mask,s->done_mask,s->rival_unlocked_mask,(uint32_t)s->phase,s->flow_bin,s->special_flags};
    for(unsigned i=0;i<12;i++)put(raw+16+i*4,fields[i]);
    put(raw+64,(uint32_t)s->run_serial);put(raw+68,(uint32_t)(s->run_serial>>32));put(raw+72,(uint32_t)s->active_run);put(raw+76,(uint32_t)(s->active_run>>32));put(raw+80,s->active_event);put(raw+84,(unsigned)s->result_finished|((unsigned)s->cash_latched<<1));
    for(unsigned i=0;i<16;i++){put(raw+128+i*4,s->completed_challenges[i]);put(raw+192+i*4,s->boss_placements[i]);}
    for(unsigned i=0;i<MW_CAREER_LEDGER_WINS;i++)put(raw+256+i*4,s->won[i]);
    put(raw+12,crc(raw+16,sizeof(raw)-16));memcpy(data,raw,sizeof(raw));return true;
}
bool mw_career_ledger_load(MwCareerLedger *out,const MwCareerProgressionPack *p,uint32_t alias,const void *data,size_t bytes){
    if(!out||!p||!p->data||!alias||!data||bytes!=MW_CAREER_LEDGER_SAVE_BYTES)return false;
    const unsigned char *raw=data;
    if(memcmp(raw,"NCL1",4)||word(raw+4)!=1||word(raw+8)!=bytes||word(raw+12)!=crc(raw+16,bytes-16)||word(raw+16)!=alias||word(raw+84)>3)return false;
    for(unsigned i=88;i<128;i++)if(raw[i])return false;
    for(unsigned i=1280;i<bytes;i++)if(raw[i])return false;
    MwCareerLedger s={.alias_id=word(raw+16),.pack_crc=word(raw+20),.current_bin=word(raw+24),.cash=word(raw+28),.total_bounty=word(raw+32),.won_count=word(raw+36),.entered_mask=word(raw+40),.done_mask=word(raw+44),.rival_unlocked_mask=word(raw+48),.phase=(MwCareerLedgerPhase)word(raw+52),.flow_bin=word(raw+56),.special_flags=word(raw+60),.run_serial=(uint64_t)word(raw+64)|((uint64_t)word(raw+68)<<32),.active_run=(uint64_t)word(raw+72)|((uint64_t)word(raw+76)<<32),.active_event=word(raw+80),.result_finished=!!(word(raw+84)&1),.cash_latched=!!(word(raw+84)&2)};
    for(unsigned i=0;i<16;i++){s.completed_challenges[i]=word(raw+128+i*4);s.boss_placements[i]=word(raw+192+i*4);}
    for(unsigned i=0;i<MW_CAREER_LEDGER_WINS;i++)s.won[i]=word(raw+256+i*4);
    if(!valid(&s,p))return false;
    *out=s;return true;
}
