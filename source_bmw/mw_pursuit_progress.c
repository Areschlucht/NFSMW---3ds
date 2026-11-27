#include "mw_pursuit_progress.h"
#include <math.h>
#include <string.h>
static float f32(float x){volatile float y=x;return y;}
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char *p){uint32_t b=word(p);float f;memcpy(&f,&b,4);return f;}
static void put(unsigned char *p,uint32_t x){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(x>>(i*8));}
static void putreal(unsigned char *p,float x){uint32_t u;memcpy(&u,&x,4);put(p,u);}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool hash(const unsigned char *p,const char *s){for(unsigned i=0;i<32;i++){unsigned a=(unsigned char)s[i*2],b=(unsigned char)s[i*2+1];a=a>='a'?a-'a'+10:a-'0';b=b>='a'?b-'a'+10:b-'0';if(p[i]!=a*16+b)return false;}return true;}
bool mw_pursuit_milestone_goal(const MwPursuitMilestone *s,float v,bool *out){
    if(!s||!out||!isfinite(v)||!isfinite(s->required))return false;
    float difference=f32(s->required-v);if(!(s->flags&1))difference=-difference;
    *out=difference<=0;return true;
}
bool mw_pursuit_milestone_progress(MwPursuitMilestone *s,float value,bool *out){
    if(!s||!out)return false;
    bool reached;
    if(!mw_pursuit_milestone_goal(s,value,&reached))return false;
    *out=s->state==2&&reached;if(*out)s->state=3;return true;
}
bool mw_pursuit_milestone_end(MwPursuitMilestone *s,bool escaped,float value,bool *out){
    if(!s||!out||!isfinite(value)||!isfinite(s->required))return false;
    *out=s->state==3&&escaped;
    if(s->state==3){if(escaped){s->recorded=s->flags&2?s->required:value;s->state=4;}else s->state=2;}
    return true;
}
bool mw_pursuit_type_track(MwPursuitTypeProgress *s,float value,bool *best){
    if(!s||!best||!isfinite(value)||!isfinite(s->best))return false;
    *best=s->best==-1||((s->flags&1)?value>s->best:value<s->best);
    s->current=value;if(*best)s->best=value;return true;
}
bool mw_pursuit_speedtrap_notify(MwPursuitSpeedTrap *s,float speed,bool *out){
    if(!s||!out||!isfinite(speed))return false;
    *out=(s->flags&3)==3;if(*out){s->flags=(uint16_t)((s->flags|4)&~2u);s->recorded_mps=speed;}
    return true;
}
int32_t mw_pursuit_cost_to_state(const MwPursuitCostCounters *c){
    if(!c)return 0;
    uint32_t total=(uint32_t)c->cops_destroyed*5000u+(uint32_t)c->heli_spawns*2000u+
        (uint32_t)c->roadblocks_deployed*500u+(uint32_t)c->cops_damaged*250u+
        (uint32_t)c->traffic_hit*500u+(uint32_t)c->spikes_deployed*250u+
        (uint32_t)c->heli_spikes_deployed*225u+(uint32_t)c->cop_cars_deployed*250u+
        (uint32_t)c->support_deployed*450u+(uint32_t)c->property_damage_value;
    int32_t signed_total;memcpy(&signed_total,&total,4);return signed_total;
}
bool mw_pursuit_cop_score(MwPursuitCopScore *s,int32_t points,float window,bool stats,bool credit){
    if(!s||!isfinite(s->bonus_timer)||!isfinite(window)||window<0||points<0||s->pending<0||s->multiplier>3||s->destroyed==INT32_MAX)return false;
    if(!stats)return true;
    MwPursuitCopScore next=*s;
    if(next.bonus_timer>0){if(next.multiplier<=2)next.multiplier++;}else {next.bonus_timer=0;next.multiplier=1;}
    uint64_t award=(uint64_t)(uint32_t)points*next.multiplier;
    if(award>INT32_MAX||(credit&&(uint32_t)next.pending>INT32_MAX-award))return false;
    next.bonus_timer=window;if(credit)next.pending+=(int32_t)award;next.destroyed++;
    *s=next;return true;
}
bool mw_pursuit_clock_score(MwPursuitClockScore *s,float seconds,uint32_t status,int32_t rep,bool stats,bool credit){
    if(!s||!isfinite(s->duration)||s->duration<0||!isfinite(s->bonus_timer)||!isfinite(seconds)||seconds<=0||status>4||rep<0||s->pending<0)return false;
    float duration=status==2||!stats?s->duration:f32(s->duration+seconds),timer=f32(s->bonus_timer-seconds);
    float before=f32(s->duration*.10000000149011612f),after=f32(duration*.10000000149011612f);
    if(!isfinite(duration)||!isfinite(timer)||before>=2147483648.0f||after>=2147483648.0f)return false;
    uint32_t award=(uint32_t)before!=(uint32_t)after&&credit?(uint32_t)rep:0;
    if((uint32_t)s->pending>INT32_MAX-award)return false;
    s->duration=duration;s->bonus_timer=timer;s->pending+=(int32_t)award;return true;
}
bool mw_pursuit_profile_commit(MwPursuitProfileScore *s,uint32_t pending,bool escaped){
    if(!s)return false;
    if(escaped){s->bounty+=pending;s->evaded=(uint16_t)(s->evaded+1);}else s->busted=(uint16_t)(s->busted+1);
    return true;
}
static int find_type(const MwPursuitProgressPack *p,uint32_t key){
    for(unsigned i=0;i<p->types;i++)if(word(p->data+p->type_at+i*16)==key)return (int)i;
    return -1;
}
bool mw_pursuit_progress_pack_open(MwPursuitProgressPack *out,const void *data,size_t bytes){
    if(!out||!data||bytes<160||bytes>32768)return false;
    const unsigned char *p=data;
    if(memcmp(p,"NPM1",4)||word(p+4)!=2||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16))return false;
    MwPursuitProgressPack v={.data=p,.bytes=bytes,.types=word(p+16),.milestones=word(p+20),.traps=word(p+24),
        .type_at=word(p+28),.milestone_at=word(p+32),.trap_at=word(p+36),.crc=word(p+12)};
    v.cops=word(p+40);v.cop_at=word(p+44);v.levels=word(p+48);v.level_at=word(p+52);
    if(!v.types||v.types>32||v.milestones>128||v.traps>128||v.type_at!=160||!v.cops||v.cops>64||!v.levels||v.levels>64||
       v.milestone_at!=160+v.types*16||v.trap_at!=v.milestone_at+v.milestones*32||
       v.cop_at!=v.trap_at+v.traps*48||v.level_at!=v.cop_at+v.cops*48||bytes!=v.level_at+(size_t)v.levels*16)return false;
    for(unsigned i=56;i<64;i++)if(p[i])return false;
    if(!hash(p+64,"7ac98113d931cd90c68dbdb8e6ba94c643eef85a9af076a5f2e71ac4072d9ab6")||
       !hash(p+96,"5b69c44ffcfc7013a3f24900b33617002b1f68f2484a9108daa5bfe5d72ad20c")||
       !hash(p+128,"33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166"))return false;
    uint32_t previous=0;
    for(unsigned i=0;i<v.types;i++){
        const unsigned char *r=p+v.type_at+i*16;uint32_t key=word(r);
        if(!key||key<=previous||word(r+4)>3||word(r+12))return false;
        previous=key;
    }
    previous=0;
    for(unsigned i=0;i<v.milestones;i++){
        const unsigned char *r=p+v.milestone_at+i*32;uint32_t key=word(r);
        if(!key||key<=previous||find_type(&v,word(r+4))<0||!word(r+8)||word(r+8)>15||
           word(r+12)>3||!isfinite(real(r+16))||word(r+20)>INT32_MAX||word(r+24)||word(r+28))return false;
        previous=key;
    }
    previous=0;
    for(unsigned i=0;i<v.traps;i++){
        const unsigned char *r=p+v.trap_at+i*48;uint32_t key=word(r);
        if(!key||key<=previous||!word(r+4)||word(r+4)>15||word(r+8)>INT32_MAX||
           !isfinite(real(r+12))||real(r+12)<=0||!isfinite(real(r+28))||real(r+28)<=0||
           word(r+36)||word(r+40)||word(r+44))return false;
        for(unsigned j=16;j<28;j+=4)if(!isfinite(real(r+j)))return false;
        previous=key;
    }
    previous=0;
    for(unsigned i=0;i<v.cops;i++){
        const unsigned char *r=p+v.cop_at+i*48;uint32_t key=word(r),n=word(r+4);
        if(!key||key<=previous||!n||n>10)return false;
        for(unsigned j=0;j<10;j++)if((j<n&&word(r+8+j*4)>INT32_MAX)||(j>=n&&word(r+8+j*4)))return false;
        previous=key;
    }
    previous=0;
    for(unsigned i=0;i<v.levels;i++){
        const unsigned char *r=p+v.level_at+i*16;uint32_t key=word(r);
        if(!key||key<=previous||!isfinite(real(r+4))||real(r+4)<0||word(r+8)>INT32_MAX||word(r+12))return false;
        previous=key;
    }
    *out=v;return true;
}
bool mw_pursuit_progress_speedtrap(const MwPursuitProgressPack *p,unsigned i,MwPursuitSpeedTrapDefinition *out){
    if(!p||!p->data||i>=p->traps||!out)return false;
    const unsigned char *r=p->data+p->trap_at+i*48;
    MwPursuitSpeedTrapDefinition d={.key=word(r),.bin=word(r+4),.bounty=word(r+8),.required_kmh=real(r+12),.radius=real(r+28)};
    for(unsigned j=0;j<3;j++)d.position[j]=real(r+16+j*4);
    *out=d;return true;
}
bool mw_pursuit_progress_start(MwPursuitProgress *out,const MwPursuitProgressPack *p,uint32_t alias,uint32_t car,uint32_t bounty){
    if(!out||!p||!p->data||!alias||!car)return false;
    MwPursuitProgress s={.alias_id=alias,.car_key=car,.pack_crc=p->crc,.total_bounty=bounty,
        .type_count=p->types,.milestone_count=p->milestones,.trap_count=p->traps};
    for(unsigned i=0;i<s.type_count;i++){
        const unsigned char *r=p->data+p->type_at+i*16;
        s.types[i]=(MwPursuitTypeProgress){word(r),word(r+4),-1,-1};
    }
    for(unsigned i=0;i<s.milestone_count;i++){
        const unsigned char *r=p->data+p->milestone_at+i*32;
        s.milestones[i]=(MwPursuitMilestone){word(r+4),word(r),1,(uint8_t)word(r+12),(uint16_t)word(r+8),real(r+16),0};
    }
    for(unsigned i=0;i<s.trap_count;i++){
        const unsigned char *r=p->data+p->trap_at+i*48;
        s.traps[i]=(MwPursuitSpeedTrap){0,(uint16_t)word(r+4),word(r),word(r+32),f32(real(r+12)*.2777799963951111f),0};
    }
    *out=s;return true;
}
static bool valid(const MwPursuitProgress *s){
    return s&&s->alias_id&&s->car_key&&s->type_count&&s->type_count<=32&&s->milestone_count<=128&&s->trap_count<=128&&
        s->destroyed_count<=MW_PURSUIT_DESTROYED&&s->damaged_count<=MW_PURSUIT_DESTROYED&&isfinite(s->duration)&&s->duration>=0&&isfinite(s->cop_bonus_timer)&&
        s->pending_normal>=0&&s->pending_cop>=0&&s->cop_bonus_multiplier<=3&&s->cops_destroyed==s->destroyed_count&&
        ((s->active&&s->active_run&&s->active_run==s->serial)||(!s->active&&!s->active_run));
}
bool mw_pursuit_progress_bind_car(MwPursuitProgress *s,uint32_t car,uint16_t evaded,uint16_t busted){
    if(!valid(s)||!car||s->active)return false;
    s->car_key=car;s->evaded_count=evaded;s->busted_count=busted;return true;
}
bool mw_pursuit_progress_enable_bin(MwPursuitProgress *s,unsigned bin){
    if(!valid(s)||!bin||bin>15)return false;
    for(unsigned i=0;i<s->milestone_count;i++)if(s->milestones[i].bin==bin&&s->milestones[i].state==1)s->milestones[i].state=2;
    for(unsigned i=0;i<s->trap_count;i++)if(s->traps[i].bin==bin)s->traps[i].flags|=3;
    return true;
}
bool mw_pursuit_progress_begin(MwPursuitProgress *s,uint64_t *run){
    if(!valid(s)||!run||s->active||s->serial==UINT64_MAX)return false;
    for(unsigned i=0;i<s->type_count;i++)if(s->types[i].flags&2)s->types[i].current=s->types[i].best=-1;
    s->duration=0;s->cop_bonus_timer=0;s->cop_bonus_multiplier=0;s->cops_destroyed=0;
    s->pending_normal=0;s->pending_cop=0;s->destroyed_count=0;memset(s->destroyed,0,sizeof(s->destroyed));
    s->damaged_count=0;memset(s->damaged,0,sizeof(s->damaged));
    s->active=true;s->active_run=++s->serial;*run=s->active_run;return true;
}
static int type_index(const MwPursuitProgress *s,uint32_t key){for(unsigned i=0;i<s->type_count;i++)if(s->types[i].key==key)return (int)i;
    return -1;}
static bool track(MwPursuitProgress *s,uint32_t key,float value,bool world,MwPursuitProgressChange *change){
    int at=type_index(s,key);if(at<0)return false;bool best;
    if(!mw_pursuit_type_track(s->types+at,value,&best))return false;
    if(best&&world)for(unsigned i=0;i<s->milestone_count;i++)if(s->milestones[i].type_key==key){
        bool reached;if(!mw_pursuit_milestone_progress(s->milestones+i,value,&reached))return false;
        if(reached){change->at_stake[i/32]|=1u<<(i%32);change->progress_changed=true;}
    }
    return true;
}
static const unsigned char *record_find(const MwPursuitProgressPack *p,uint32_t at,unsigned count,unsigned stride,uint32_t key){
    for(unsigned i=0;i<count;i++){const unsigned char *r=p->data+at+(size_t)i*stride;if(word(r)==key)return r;}return NULL;
}
bool mw_pursuit_progress_tick(MwPursuitProgress *s,const MwPursuitProgressPack *p,uint64_t run,uint64_t sequence,float seconds,uint32_t level,uint32_t status,bool stats,bool world,int32_t race_type,MwPursuitProgressChange *out){
    if(!valid(s)||!p||!p->data||p->crc!=s->pack_crc||!out||!s->active||run!=s->active_run||!sequence||sequence<=s->last_event||!isfinite(seconds)||seconds<=0||status>4)return false;
    const unsigned char *row=record_find(p,p->level_at,p->levels,16,level);if(!row)return false;
    MwPursuitClockScore score={s->duration,s->cop_bonus_timer,s->pending_normal};
    if(!mw_pursuit_clock_score(&score,seconds,status,(int32_t)word(row+8),stats,world||race_type==8))return false;
    MwPursuitProgress next=*s;MwPursuitProgressChange change={0};
    if(stats&&status!=2&&!track(&next,0x033fa23a,score.duration,world,&change))return false;
    next.duration=score.duration;next.cop_bonus_timer=score.bonus_timer;next.pending_normal=score.pending;next.last_event=sequence;
    *s=next;*out=change;return true;
}
bool mw_pursuit_progress_cop_destroyed(MwPursuitProgress *s,const MwPursuitProgressPack *p,uint64_t run,uint64_t sequence,uint64_t identity,uint32_t profile,unsigned heat,uint32_t level,bool stats,bool world,int32_t race_type,MwPursuitProgressChange *out){
    if(!valid(s)||!p||!p->data||p->crc!=s->pack_crc||!out||!s->active||run!=s->active_run||
       !identity||!sequence||sequence<=s->last_event||s->destroyed_count>=MW_PURSUIT_DESTROYED||s->cops_destroyed==INT32_MAX)return false;
    for(unsigned i=0;i<s->destroyed_count;i++)if(s->destroyed[i]==identity)return false;
    const unsigned char *cop=record_find(p,p->cop_at,p->cops,48,profile),*lev=record_find(p,p->level_at,p->levels,16,level);
    if(!cop||!lev||heat>=word(cop+4))return false;
    MwPursuitProgress next=*s;MwPursuitProgressChange change={0};
    MwPursuitCopScore score={next.cop_bonus_timer,next.cop_bonus_multiplier,next.cops_destroyed,next.pending_cop};
    if(!mw_pursuit_cop_score(&score,(int32_t)word(cop+8+heat*4),real(lev+4),stats,world||race_type==8))return false;
    next.cop_bonus_timer=score.bonus_timer;next.cop_bonus_multiplier=score.multiplier;next.cops_destroyed=score.destroyed;next.pending_cop=score.pending;
    if(stats){
        next.destroyed[next.destroyed_count++]=identity;
        if(!track(&next,0x3fd1884d,(float)next.cops_destroyed,world,&change))return false;
    }
    next.last_event=sequence;*s=next;*out=change;return true;
}
bool mw_pursuit_progress_cop_damaged(MwPursuitProgress *s,uint64_t run,uint64_t sequence,uint64_t identity,bool stats,bool world,MwPursuitProgressChange *out){
    if(!valid(s)||!out||!s->active||run!=s->active_run||!identity||!sequence||sequence<=s->last_event||s->damaged_count>=MW_PURSUIT_DESTROYED)return false;
    for(unsigned i=0;i<s->damaged_count;i++)if(s->damaged[i]==identity)return false;
    MwPursuitProgress next=*s;MwPursuitProgressChange change={0};int at=type_index(&next,0x850a64bc);if(at<0)return false;
    float value=next.types[at].current==-1?1:f32(next.types[at].current+1);
    if(stats){
        if(!track(&next,0x850a64bc,value,world,&change))return false;
        next.damaged[next.damaged_count++]=identity;
    }next.last_event=sequence;*s=next;*out=change;return true;
}
bool mw_pursuit_progress_observe(MwPursuitProgress *s,uint64_t run,uint64_t sequence,const MwPursuitCostCounters *cost,int32_t lifetime,bool world,MwPursuitProgressChange *out){
    if(!valid(s)||!cost||!out||!s->active||run!=s->active_run||!sequence||sequence<=s->last_event)return false;
    MwPursuitProgress next=*s;MwPursuitProgressChange change={0};
    uint32_t sum=(uint32_t)s->pending_normal+(uint32_t)s->pending_cop;int32_t pending;memcpy(&pending,&sum,4);
    if(!track(&next,0xfd989a3a,(float)mw_pursuit_cost_to_state(cost),world,&change)||
       !track(&next,0xdcfc0710,(float)lifetime,world,&change)||
       !track(&next,0x2377e50d,(float)pending,world,&change))return false;
    next.last_event=sequence;*s=next;*out=change;return true;
}
bool mw_pursuit_progress_track(MwPursuitProgress *s,uint64_t run,uint64_t sequence,uint32_t key,float value,bool world,MwPursuitProgressChange *out){
    if(!valid(s)||!out||!sequence||sequence<=s->last_event||!isfinite(value))return false;
    int at=type_index(s,key);if(at<0||((s->types[at].flags&2)&&(!s->active||run!=s->active_run))||
       (run&&(!s->active||run!=s->active_run)))return false;
    MwPursuitProgress next=*s;MwPursuitProgressChange c={0};if(!track(&next,key,value,world,&c))return false;
    next.last_event=sequence;*s=next;*out=c;return true;
}
bool mw_pursuit_progress_end(MwPursuitProgress *s,const MwPursuitProgressPack *p,uint64_t run,uint64_t sequence,bool escaped,float duration,bool world,MwPursuitProgressChange *out){
    if(!valid(s)||!p||!p->data||p->crc!=s->pack_crc||!out||!s->active||run!=s->active_run||
       !sequence||sequence<=s->last_event||!isfinite(duration)||duration<0||duration!=s->duration)return false;
    MwPursuitProgress next=*s;MwPursuitProgressChange c={.pursuit_ended=true,.escaped=escaped,.profile_changed=true};
    if(escaped&&!track(&next,0x5392e4fd,duration,world,&c))return false;
    if(escaped){
        uint32_t pending=(uint32_t)next.pending_normal+(uint32_t)next.pending_cop;
        if(UINT32_MAX-next.total_bounty<pending)return false;
        c.bounty_awarded=pending;
    }
    MwPursuitProfileScore profile={next.total_bounty,next.evaded_count,next.busted_count};
    if(!mw_pursuit_profile_commit(&profile,(uint32_t)next.pending_normal+(uint32_t)next.pending_cop,escaped))return false;
    next.total_bounty=profile.bounty;next.evaded_count=profile.evaded;next.busted_count=profile.busted;
    next.pending_normal=0;next.pending_cop=0;
    for(unsigned i=0;i<next.milestone_count;i++)if(next.milestones[i].state==3){
        int at=type_index(&next,next.milestones[i].type_key);if(at<0)return false;
        c.progress_changed=true;
        bool done;if(!mw_pursuit_milestone_end(next.milestones+i,escaped,next.types[at].current,&done))return false;
        if(done){
            uint32_t bounty=word(p->data+p->milestone_at+i*32+20);
            if(UINT32_MAX-c.bounty_awarded<bounty||UINT32_MAX-next.total_bounty<bounty)return false;
            c.bounty_awarded+=bounty;next.total_bounty+=bounty;c.completed[i/32]|=1u<<(i%32);
            c.profile_changed=true;c.progress_changed=true;
        }
    }
    next.active=false;next.active_run=0;next.last_event=sequence;*s=next;*out=c;return true;
}
bool mw_pursuit_progress_activate_speedtrap(MwPursuitProgress *s,uint32_t key){
    if(!valid(s))return false;
    for(unsigned i=0;i<s->trap_count;i++)if(s->traps[i].key==key){if(!(s->traps[i].flags&1))return false;s->traps[i].flags|=2;return true;}
    return false;
}
bool mw_pursuit_progress_trigger_speedtrap(MwPursuitProgress *s,const MwPursuitProgressPack *p,uint64_t seq,uint32_t key,float speed,bool player,bool world,MwPursuitProgressChange *out){
    if(!valid(s)||!p||!p->data||p->crc!=s->pack_crc||!out||!seq||seq<=s->last_event||!player||!world||s->active||!isfinite(speed)||speed<0)return false;
    for(unsigned i=0;i<s->trap_count;i++)if(s->traps[i].key==key){
        MwPursuitProgress next=*s;MwPursuitProgressChange c={0};MwPursuitSpeedTrapDefinition d;
        if(!mw_pursuit_progress_speedtrap(p,i,&d))return false;
        if(speed>d.required_kmh){
            bool done;if(!mw_pursuit_speedtrap_notify(next.traps+i,f32(speed*.2777799963951111f),&done))return false;
            if(done){
                if(world){if(UINT32_MAX-next.total_bounty<d.bounty)return false;next.total_bounty+=d.bounty;c.bounty_awarded=d.bounty;c.profile_changed=true;}
                c.speedtraps[i/32]|=1u<<(i%32);c.progress_changed=true;
            }
        }
        next.last_event=seq;*s=next;*out=c;return true;
    }return false;
}
bool mw_pursuit_progress_summary(const MwPursuitProgress *s,unsigned bin,uint32_t *done,uint32_t *bounty){
    if(!valid(s)||!bin||bin>15||!done||!bounty)return false;
    uint32_t count=0;for(unsigned i=0;i<s->milestone_count;i++)if(s->milestones[i].bin==bin&&s->milestones[i].state==4)count++;
    for(unsigned i=0;i<s->trap_count;i++)if(s->traps[i].bin==bin&&(s->traps[i].flags&4))count++;
    *done=count;*bounty=s->total_bounty;return true;
}
bool mw_pursuit_progress_save(const MwPursuitProgress *s,void *data,size_t bytes){
    if(!valid(s)||!data||bytes!=MW_PURSUIT_PROGRESS_SAVE_BYTES)return false;
    unsigned char image[MW_PURSUIT_PROGRESS_SAVE_BYTES]={0};memcpy(image,"PPS1",4);
    put(image+4,1);put(image+8,bytes);put(image+16,s->alias_id);put(image+20,s->car_key);put(image+24,s->pack_crc);put(image+28,s->total_bounty);
    const uint64_t ids[]={s->serial,s->active_run,s->last_event};for(unsigned i=0;i<3;i++){put(image+32+i*8,(uint32_t)ids[i]);put(image+36+i*8,(uint32_t)(ids[i]>>32));}
    put(image+56,s->active);put(image+60,s->type_count);put(image+64,s->milestone_count);put(image+68,s->trap_count);
    putreal(image+72,s->duration);putreal(image+76,s->cop_bonus_timer);put(image+80,s->cop_bonus_multiplier);
    put(image+84,s->cops_destroyed);put(image+88,(uint32_t)s->pending_normal);put(image+92,(uint32_t)s->pending_cop);
    put(image+96,s->destroyed_count);put(image+100,s->evaded_count|(uint32_t)s->busted_count<<16);
    put(image+104,s->damaged_count);
    size_t at=128;
    for(unsigned i=0;i<s->type_count;i++,at+=8){if(!isfinite(s->types[i].current)||!isfinite(s->types[i].best))return false;putreal(image+at,s->types[i].current);putreal(image+at+4,s->types[i].best);}
    for(unsigned i=0;i<s->milestone_count;i++,at+=8){const MwPursuitMilestone *m=s->milestones+i;if(!isfinite(m->recorded)||m->state<1||m->state>4||m->flags>3)return false;put(image+at,m->state|(uint32_t)m->flags<<8|(uint32_t)m->bin<<16);putreal(image+at+4,m->recorded);}
    for(unsigned i=0;i<s->trap_count;i++,at+=8){if(!isfinite(s->traps[i].recorded_mps)||(s->traps[i].flags&~7u))return false;put(image+at,s->traps[i].flags|(uint32_t)s->traps[i].bin<<16);putreal(image+at+4,s->traps[i].recorded_mps);}
    for(unsigned i=0;i<s->destroyed_count;i++,at+=8){if(!s->destroyed[i])return false;put(image+at,(uint32_t)s->destroyed[i]);put(image+at+4,(uint32_t)(s->destroyed[i]>>32));}
    for(unsigned i=0;i<s->damaged_count;i++,at+=8){if(!s->damaged[i])return false;put(image+at,(uint32_t)s->damaged[i]);put(image+at+4,(uint32_t)(s->damaged[i]>>32));}
    put(image+12,crc(image+16,bytes-16));memcpy(data,image,bytes);return true;
}
bool mw_pursuit_progress_load(MwPursuitProgress *out,const MwPursuitProgressPack *p,uint32_t alias,const void *data,size_t bytes){
    if(!out||!p||!p->data||!data||bytes!=MW_PURSUIT_PROGRESS_SAVE_BYTES)return false;
    const unsigned char *b=data;
    if(memcmp(b,"PPS1",4)||word(b+4)!=1||word(b+8)!=bytes||word(b+12)!=crc(b+16,bytes-16)||word(b+16)!=alias||word(b+24)!=p->crc||word(b+56)>1||
       word(b+60)!=p->types||word(b+64)!=p->milestones||word(b+68)!=p->traps)return false;
    for(unsigned i=108;i<128;i++)if(b[i])return false;
    MwPursuitProgress s;if(!mw_pursuit_progress_start(&s,p,alias,word(b+20),word(b+28)))return false;
    uint64_t *ids[]={&s.serial,&s.active_run,&s.last_event};for(unsigned i=0;i<3;i++)*ids[i]=(uint64_t)word(b+32+i*8)|(uint64_t)word(b+36+i*8)<<32;
    s.active=word(b+56)!=0;s.duration=real(b+72);s.cop_bonus_timer=real(b+76);s.cop_bonus_multiplier=word(b+80);
    s.cops_destroyed=word(b+84);uint32_t normal=word(b+88),cop=word(b+92);memcpy(&s.pending_normal,&normal,4);memcpy(&s.pending_cop,&cop,4);
    s.destroyed_count=word(b+96);s.evaded_count=(uint16_t)word(b+100);s.busted_count=(uint16_t)(word(b+100)>>16);
    s.damaged_count=word(b+104);
    if(!valid(&s))return false;
    size_t at=128;
    for(unsigned i=0;i<s.type_count;i++,at+=8){s.types[i].current=real(b+at);s.types[i].best=real(b+at+4);if(!isfinite(s.types[i].current)||!isfinite(s.types[i].best))return false;}
    for(unsigned i=0;i<s.milestone_count;i++,at+=8){uint32_t v=word(b+at);MwPursuitMilestone *m=s.milestones+i;
        if((v>>16)!=m->bin||(v&255)<1||(v&255)>4||((v>>8)&255)>3||((v>>8)&1)!=(m->flags&1)||!isfinite(real(b+at+4)))return false;
        m->state=(uint8_t)v;m->flags=(uint8_t)(v>>8);m->recorded=real(b+at+4);
    }
    for(unsigned i=0;i<s.trap_count;i++,at+=8){uint32_t v=word(b+at);if((v>>16)!=s.traps[i].bin||(v&0xffff)>7||!isfinite(real(b+at+4)))return false;
        s.traps[i].flags=(uint16_t)v;s.traps[i].recorded_mps=real(b+at+4);
    }
    for(unsigned i=0;i<s.destroyed_count;i++,at+=8){s.destroyed[i]=(uint64_t)word(b+at)|(uint64_t)word(b+at+4)<<32;if(!s.destroyed[i])return false;
        for(unsigned j=0;j<i;j++)if(s.destroyed[j]==s.destroyed[i])return false;}
    for(unsigned i=0;i<s.damaged_count;i++,at+=8){s.damaged[i]=(uint64_t)word(b+at)|(uint64_t)word(b+at+4)<<32;if(!s.damaged[i])return false;
        for(unsigned j=0;j<i;j++)if(s.damaged[j]==s.damaged[i])return false;}
    for(;at<bytes;at++)if(b[at])return false;
    if(!valid(&s))return false;
    *out=s;return true;
}
