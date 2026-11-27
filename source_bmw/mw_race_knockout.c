#include "mw_race_knockout.h"
#include <math.h>
#include <string.h>
static int32_t signed_word(uint32_t v){int32_t s;memcpy(&s,&v,4);return s;}
static float f32(float v){volatile float x=v;return x;}
bool mw_race_knockout_plan(const MwRaceKnockoutInput *in,MwRaceKnockoutPlan *out){
    if(!in||!out||!in->roster_admitted||!in->racers||!in->racer_count||
       in->racer_count>MW_RACE_KNOCKOUT_MAX_RACERS)return false;
    MwRaceKnockoutPlan plan={0};
    if(in->original_type==3){
        plan.threshold=signed_word((uint32_t)in->opponents-
            (uint32_t)in->finished_lap*(uint32_t)in->knockouts_per_lap+1u);
        for(size_t i=0;i<in->racer_count;i++)
            if(in->racers[i].completed_laps>=in->finished_lap)plan.completed_count++;
        if((int32_t)plan.completed_count==plan.threshold){
            for(size_t i=0;i<in->racer_count;i++)
                if(!in->racers[i].knocked_out&&in->racers[i].completed_laps<in->finished_lap)
                    plan.racer_indices[plan.count++]=(uint32_t)i;
        }
    }
    *out=plan;return true;
}
bool mw_race_knockout_apply(MwRaceKnockoutRacer *state,const float now[3],bool *ranks){
    if(!state||!now||!ranks)return false;
    MwRaceKnockoutRacer next=*state;
    if(next.finished_racing){*ranks=false;return true;}
    for(unsigned i=0;i<3;i++){
        MwRaceKnockoutTimer *t=next.timers+i;
        if(!isfinite(now[i])||!isfinite(t->start_time)||!isfinite(t->total_time))return false;
        if(t->running)t->total_time=f32(t->total_time+f32(now[i]-t->start_time));
        if(!isfinite(t->total_time))return false;
        t->running=0;
    }
    next.knocked_out=true;*state=next;*ranks=true;return true;
}
