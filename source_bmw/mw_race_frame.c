#include "mw_race_frame.h"
#include <math.h>
#include <string.h>

typedef struct {bool present;double fraction;uint32_t gate;} Crossing;
typedef struct {const MwRaceKnockoutHooks *outer;bool active,failed;} Transaction;
static bool lap_begin(void *context){Transaction *t=context;return t->active&&!t->failed;}
static bool lap_apply(void *context,uint32_t i,uintptr_t actor){
    Transaction *t=context;
    if(!t->active||t->failed||!t->outer->apply(t->outer->context,i,actor)){t->failed=true;return false;}
    return true;
}
/* Per-lap commits remain staged inside the outer whole-frame transaction. */
static void lap_commit(void *context){(void)context;}
static void lap_abort(void *context){((Transaction *)context)->failed=true;}
static bool finite_point(const float p[3]){return isfinite(p[0])&&isfinite(p[1])&&isfinite(p[2]);}
static bool next_crossing(const MwEventCatalog *catalog,const MwRaceFrameMotion *m,
    const MwRaceKnockoutParticipant *p,double cursor,Crossing *out){
    *out=(Crossing){0};
    if(*p->knocked_out||p->progress->finished)return true;
    const MwRaceProgress *s=p->progress;
    if(!s->running||s->next>s->route.count||!s->lap||s->lap>s->route.laps)return false;
    uint32_t key=s->next<s->route.count?s->route.checkpoints[s->next]:s->route.finish;
    MwEventNode node;if(!mw_event_catalog_node(catalog,key,&node))return false;
    float from[3];
    for(unsigned a=0;a<3;a++)from[a]=(float)((double)m->from_source[a]+((double)m->to_source[a]-m->from_source[a])*cursor);
    double fraction;
    if(!mw_playable_race_sweep(&node,from,m->to_source,m->radius,&fraction))return true;
    double whole=cursor+(1.0-cursor)*fraction;
    if(!isfinite(whole)||whole<cursor||whole>1)return false;
    *out=(Crossing){true,whole,key};return true;
}
static uint64_t at_time(uint64_t elapsed,double fraction){
    if(fraction<=0)return 0;
    if(fraction>=1)return elapsed;
    double t=(double)elapsed*fraction;
    return t>=(double)elapsed?elapsed:(uint64_t)t;
}
static bool tick_roster(const MwRaceKnockoutParticipant *p,size_t count,uint64_t elapsed){
    for(size_t i=0;i<count;i++)if(!*p[i].knocked_out&&!p[i].progress->finished&&
        !mw_race_tick(p[i].progress,elapsed))return false;
    return true;
}
bool mw_race_frame_step(MwPlayableRace *r,uintptr_t player_actor,
    const MwRaceFrameMotion *motion,size_t count,uint64_t elapsed,
    const MwRaceKnockoutParticipant *p,const MwRaceKnockoutHooks *hooks,MwRaceFrameResult *out){
    if(!r||!r->session||!r->catalog||!motion||!p||!hooks||!out||
       !hooks->begin||!hooks->apply||!hooks->commit||!hooks->abort||
       !count||count>MW_RACE_FRAME_MAX_RACERS||r->phase!=MW_PLAYABLE_RUNNING||
       r->session->phase!=MW_SESSION_RUNNING||r->session->original_type!=3||
       !r->session->knockout_admitted||player_actor!=r->session->player_actor||
       count!=r->session->knockout.opponent_count+1)return false;
    for(size_t i=0;i<count;i++){
        if(!p[i].admitted||!p[i].progress||!p[i].knocked_out||
           p[i].actor!=motion[i].actor||p[i].actor!=r->session->knockout_actors[i]||
           p[i].progress!=r->session->knockout_progress[i]||p[i].knocked_out!=r->session->knockout_flags[i]||
           p[i].source_key!=(i?r->session->knockout.opponent_keys[i-1]:0)||
           !finite_point(motion[i].from_source)||!finite_point(motion[i].to_source)||
           !isfinite(motion[i].radius)||motion[i].radius<0||motion[i].radius>10)return false;
        if(!elapsed&&memcmp(motion[i].from_source,motion[i].to_source,12))return false;
    }
    if(p[0].actor!=player_actor||p[0].progress!=&r->session->progress||
       memcmp(motion[0].from_source,r->previous_source,12))return false;
    MwPlayableRace old_r=*r;MwRaceSession old_s=*r->session;
    MwRaceProgress old_progress[MW_RACE_FRAME_MAX_RACERS];bool old_flags[MW_RACE_FRAME_MAX_RACERS];
    Crossing crossings[MW_RACE_FRAME_MAX_RACERS];double cursors[MW_RACE_FRAME_MAX_RACERS]={0};
    for(size_t i=0;i<count;i++){
        old_progress[i]=*p[i].progress;old_flags[i]=*p[i].knocked_out;
        if(!next_crossing(r->catalog,motion+i,p+i,0,crossings+i))return false;
    }
    Transaction transaction={hooks,true,false};
    MwRaceKnockoutHooks nested={lap_begin,lap_apply,lap_commit,lap_abort,&transaction};
    MwRaceFrameResult result={0};uint64_t timed=0;
    if(!hooks->begin(hooks->context))goto failure;
    for(;;){
        size_t selected=count;
        for(size_t i=0;i<count;i++)if(!*p[i].knocked_out&&crossings[i].present&&
            (selected==count||crossings[i].fraction<crossings[selected].fraction))selected=i;
        if(selected==count)break;
        if(result.crossed>=MW_RACE_FRAME_MAX_CROSSINGS)goto failure;
        Crossing hit=crossings[selected];uint64_t now=at_time(elapsed,hit.fraction);
        if(now<timed||!tick_roster(p,count,now-timed))goto failure;
        timed=now;cursors[selected]=hit.fraction;
        MwRaceEvent event=selected?mw_race_gate(p[selected].progress,hit.gate):
            mw_race_session_enter(r->session,player_actor,hit.gate);
        if(event==MW_RACE_IGNORED)goto failure;
        result.crossed++;
        if(!selected)r->last_gate=hit.gate;
        if(event==MW_RACE_LAP||event==MW_RACE_FINISHED||event==MW_RACE_FINISH_PENDING){
            uint32_t lap=p[selected].progress->finished?p[selected].progress->route.laps:p[selected].progress->lap-1;
            if(!selected)r->phase=MW_PLAYABLE_KNOCKOUT_PENDING;
            MwRaceKnockoutOutcome outcome;
            if(!mw_playable_race_knockout_lap(r,p[selected].actor,lap,p,count,&nested,&outcome))goto failure;
            result.lap_notifications++;result.eliminated+=outcome.plan.count;
            result.player_finished=outcome.player_finished;result.player_knocked_out=outcome.player_knocked_out;
            if(result.player_finished||result.player_knocked_out){result.finish_fraction=hit.fraction;break;}
        }
        if(!next_crossing(r->catalog,motion+selected,p+selected,cursors[selected],crossings+selected))goto failure;
    }
    if(!result.player_finished&&!result.player_knocked_out&&
       !tick_roster(p,count,elapsed-timed))goto failure;
    if(transaction.failed)goto failure;
    memcpy(r->previous_source,motion[0].to_source,12);
    transaction.active=false;hooks->commit(hooks->context);*out=result;return true;
failure:
    *r=old_r;*r->session=old_s;
    for(size_t i=0;i<count;i++){*p[i].progress=old_progress[i];*p[i].knocked_out=old_flags[i];}
    transaction.active=false;hooks->abort(hooks->context);return false;
}
