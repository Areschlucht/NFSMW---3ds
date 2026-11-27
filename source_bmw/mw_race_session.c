#include "mw_race_session.h"
#include <string.h>
static bool terminal(MwRaceSessionPhase p)
{ return p==MW_SESSION_IDLE||p==MW_SESSION_FINISHED||p==MW_SESSION_CANCELLED||p==MW_SESSION_KNOCKED_OUT; }
static bool course(const MwEventCatalog *c,const MwEventDefinition *e,MwEventNode *start)
{
    return (e->original_type==0||e->original_type==1)&&e->laps&&e->count&&e->count<=1024&&e->finish&&
        mw_event_catalog_node(c,e->start,start)&&(start->present&3u)==3u;
}
bool mw_race_session_courses(const MwEventCatalog *c,bool localized,uint32_t *keys,size_t capacity,size_t *count)
{
    if(!c||!c->data||!count)return false;
    size_t total=0;MwEventDefinition e;MwEventNode start;
    for(uint32_t i=0;i<c->events;i++)if(mw_event_catalog_get(c,i,&e)&&course(c,&e,&start)&&(!localized||*e.display_title))total++;
    if(total>capacity||(total&&!keys)){*count=total;return false;}
    size_t index=0;
    for(uint32_t i=0;i<c->events;i++)if(mw_event_catalog_get(c,i,&e)&&course(c,&e,&start)&&(!localized||*e.display_title))keys[index++]=e.key;
    *count=total;return true;
}
static bool prepare(MwRaceSession *s,const MwEventCatalog *catalog,uint32_t key,
    const MwRaceKnockoutParameters *knockout,const MwAliasStore *aliases,uintptr_t actor)
{
    if(!s||!aliases||!actor||!terminal(s->phase))return false;
    MwAliasStore selection=*aliases;
    if(!mw_alias_select(&selection,selection.selected))return false;
    MwEventDefinition event;
    MwEventNode start;
    if(!mw_event_catalog_find(catalog,key,&event))return false;
    if(knockout){
        if(event.original_type!=3||knockout->event!=key||knockout->laps!=event.laps||knockout->laps>INT32_MAX||
           !knockout->knockouts_per_lap||!knockout->opponent_count||knockout->opponent_count>=MW_RACE_KNOCKOUT_MAX_RACERS||
           knockout->knockouts_per_lap>knockout->opponent_count)return false;
        for(unsigned i=0;i<15;i++)if((i<knockout->opponent_count&&!knockout->opponent_keys[i])||
            (i>=knockout->opponent_count&&knockout->opponent_keys[i]))return false;
        event.original_type=1; /* Reuse only geometric course admission. */
        if(!course(catalog,&event,&start))return false;
    }else if(!course(catalog,&event,&start))return false;
    MwRaceSession next={.phase=MW_SESSION_LOADING,.alias_id=selection.selected,.event_key=key,.player_actor=actor,
        .original_type=knockout?3:event.original_type};
    if(knockout)next.knockout=*knockout;
    if(!mw_event_catalog_route(catalog,key,next.checkpoint_keys,1024,&next.route)||
       !mw_event_catalog_node(catalog,event.start,&next.source_start)||(next.source_start.present&3u)!=3u)return false;
    *s=next;s->route.checkpoints=s->checkpoint_keys;return true;
}
bool mw_race_session_prepare(MwRaceSession *s,const MwEventCatalog *c,uint32_t key,const MwAliasStore *a,uintptr_t actor)
{return prepare(s,c,key,NULL,a,actor);}
bool mw_race_session_prepare_knockout(MwRaceSession *s,const MwEventCatalog *c,
    const MwRaceKnockoutParameters *p,const MwAliasStore *a,uintptr_t actor)
{return p&&prepare(s,c,p->event,p,a,actor);}
static bool roster(const MwRaceSession *s,const MwRaceKnockoutParticipant *p,size_t n,bool started){
    if(!s||s->original_type!=3||!p||n!=(size_t)s->knockout.opponent_count+1||
       n>MW_RACE_KNOCKOUT_MAX_RACERS)return false;
    for(size_t i=0;i<n;i++){
        if(!p[i].admitted||!p[i].actor||!p[i].progress||!p[i].knocked_out||
           p[i].source_key!=(i?s->knockout.opponent_keys[i-1]:0)||
           (i==0&&(p[i].actor!=s->player_actor||p[i].progress!=&s->progress)))return false;
        if(started&&(p[i].actor!=s->knockout_actors[i]||p[i].progress!=s->knockout_progress[i]||
            p[i].knocked_out!=s->knockout_flags[i]))return false;
        for(size_t j=0;j<i;j++)if(p[i].actor==p[j].actor||p[i].progress==p[j].progress||p[i].knocked_out==p[j].knocked_out)return false;
        if(i||started){
            const MwRaceRoute *r=&p[i].progress->route;
            if(r->count!=s->route.count||r->laps!=s->route.laps||r->finish!=s->route.finish||!r->checkpoints||
               memcmp(r->checkpoints,s->checkpoint_keys,r->count*sizeof(uint32_t)))return false;
        }
    }return true;
}
bool mw_race_session_knockout_admit(MwRaceSession *s,const MwRaceKnockoutParticipant *p,size_t n){
    if(!s||(s->phase!=MW_SESSION_LOADING&&s->phase!=MW_SESSION_READY)||!roster(s,p,n,false))return false;
    for(size_t i=0;i<n;i++)if(*p[i].knocked_out)return false;
    for(size_t i=0;i<n;i++){
        s->knockout_actors[i]=p[i].actor;s->knockout_progress[i]=p[i].progress;s->knockout_flags[i]=p[i].knocked_out;
    }
    s->knockout_admitted=true;return true;
}
static void restore_bindings(const MwRaceKnockoutParticipant *p,size_t n,
    const MwRaceProgress old[MW_RACE_KNOCKOUT_MAX_RACERS],const bool flags[MW_RACE_KNOCKOUT_MAX_RACERS]){
    for(size_t i=0;i<n;i++){*p[i].progress=old[i];*p[i].knocked_out=flags[i];}
}
bool mw_race_session_knockout_lap(MwRaceSession *s,uintptr_t actor,uint32_t lap,
    const MwRaceKnockoutParticipant *p,size_t n,const MwRaceKnockoutHooks *h,MwRaceKnockoutOutcome *out){
    if(!s||!s->knockout_admitted||!out||!h||!h->begin||!h->apply||!h->commit||!h->abort||
       (s->phase!=MW_SESSION_RUNNING&&s->phase!=MW_SESSION_KNOCKOUT_PENDING)||
       !lap||lap>s->route.laps||!roster(s,p,n,true)||
       (s->phase==MW_SESSION_KNOCKOUT_PENDING&&lap!=s->knockout_pending_lap))return false;
    MwRaceKnockoutRacer states[MW_RACE_KNOCKOUT_MAX_RACERS]={0};
    MwRaceProgress old[MW_RACE_KNOCKOUT_MAX_RACERS];bool flags[MW_RACE_KNOCKOUT_MAX_RACERS]={0};
    bool found=false;uint32_t survivors=0;
    for(size_t i=0;i<n;i++){
        old[i]=*p[i].progress;flags[i]=*p[i].knocked_out;
        if(!old[i].lap||old[i].lap>s->route.laps)return false;
        states[i].completed_laps=old[i].finished?(int32_t)s->route.laps:(int32_t)old[i].lap-1;
        states[i].knocked_out=flags[i];states[i].finished_racing=old[i].finished;
        if(p[i].actor==actor){if(flags[i]||states[i].completed_laps!=(int32_t)lap)return false;found=true;}
        if(!flags[i])survivors++;
    }
    if(!found)return false;
    MwRaceKnockoutInput input={.original_type=3,.opponents=(int32_t)s->knockout.opponent_count,
        .knockouts_per_lap=(int32_t)s->knockout.knockouts_per_lap,.finished_lap=(int32_t)lap,
        .racers=states,.racer_count=n,.roster_admitted=true};
    MwRaceKnockoutOutcome result={0};if(!mw_race_knockout_plan(&input,&result.plan))return false;
    bool eliminate[MW_RACE_KNOCKOUT_MAX_RACERS]={0};
    for(uint32_t j=0;j<result.plan.count;j++){
        uint32_t i=result.plan.racer_indices[j];
        if(!states[i].finished_racing){eliminate[i]=true;survivors--;}
    }
    result.survivors=survivors;result.player_knocked_out=flags[0]||eliminate[0];
    result.player_finished=s->phase==MW_SESSION_KNOCKOUT_PENDING&&s->knockout_final&&!result.player_knocked_out;
    if(result.player_finished&&survivors!=1)return false;
    if(!h->begin(h->context)){
        h->abort(h->context);restore_bindings(p,n,old,flags);return false;
    }
    for(uint32_t j=0;j<result.plan.count;j++){
        uint32_t i=result.plan.racer_indices[j];
        if(!h->apply(h->context,i,p[i].actor)){
            h->abort(h->context);restore_bindings(p,n,old,flags);return false;
        }
    }
    /* Source owner effects have all been admitted. Only now freeze native
       progress and publish knockout flags; failed command batches do neither. */
    restore_bindings(p,n,old,flags);
    for(size_t i=0;i<n;i++)if(eliminate[i]){*p[i].knocked_out=true;p[i].progress->running=false;}
    if(result.player_knocked_out){s->phase=MW_SESSION_KNOCKED_OUT;s->progress.running=false;}
    else if(result.player_finished)s->phase=MW_SESSION_FINISHED;
    else if(s->phase==MW_SESSION_KNOCKOUT_PENDING)s->phase=MW_SESSION_RUNNING;
    s->knockout_pending_lap=0;s->knockout_final=false;
    h->commit(h->context);*out=result;return true;
}
bool mw_race_session_admit(MwRaceSession *s,bool render,bool collision,bool activation)
{
    if(!s||s->phase!=MW_SESSION_LOADING||!render||!collision||!activation)return false;
    s->phase=MW_SESSION_READY;return true;
}
bool mw_race_session_start(MwRaceSession *s)
{
    if(!s||s->phase!=MW_SESSION_READY||(s->original_type==3&&!s->knockout_admitted)||
       !mw_race_begin(&s->progress,&s->route))return false;
    s->phase=MW_SESSION_RUNNING;return true;
}
bool mw_race_session_pause(MwRaceSession *s)
{ if(!s||s->phase!=MW_SESSION_RUNNING)return false;s->phase=MW_SESSION_PAUSED;return true; }
bool mw_race_session_resume(MwRaceSession *s)
{ if(!s||s->phase!=MW_SESSION_PAUSED)return false;s->phase=MW_SESSION_RUNNING;return true; }
bool mw_race_session_tick(MwRaceSession *s,uint64_t dt)
{ return s&&s->phase==MW_SESSION_RUNNING&&mw_race_tick(&s->progress,dt); }
MwRaceEvent mw_race_session_enter(MwRaceSession *s,uintptr_t actor,uint32_t gate)
{
    if(!s||s->phase!=MW_SESSION_RUNNING||actor!=s->player_actor)return MW_RACE_IGNORED;
    MwRaceEvent result=mw_race_gate(&s->progress,gate);
    if(s->original_type==3&&(result==MW_RACE_LAP||result==MW_RACE_FINISHED)){
        s->knockout_final=result==MW_RACE_FINISHED;
        s->knockout_pending_lap=s->knockout_final?s->route.laps:s->progress.lap-1;
        s->phase=MW_SESSION_KNOCKOUT_PENDING;
        return s->knockout_final?MW_RACE_FINISH_PENDING:result;
    }
    if(result==MW_RACE_FINISHED)s->phase=MW_SESSION_FINISHED;
    return result;
}
bool mw_race_session_cancel(MwRaceSession *s)
{
    if(!s||terminal(s->phase))return false;
    s->phase=MW_SESSION_CANCELLED;s->progress.running=false;return true;
}
