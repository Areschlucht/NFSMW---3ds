#include "mw_pursuit_owner.h"
#include <math.h>
static float single(float x){volatile float f=x;return f;}
bool mw_pursuit_owner_busted_timer(float *timer,float increment){
    if(!timer||!isfinite(*timer)||!isfinite(increment))return false;
    float value=single(*timer+increment);if(!isfinite(value))return false;
    *timer=value>=0?value:0;return true;
}
bool mw_pursuit_owner_should_end(bool target,float evade,uint32_t status,bool busted,bool bailed,bool ready,bool *out){
    if(!out||!isfinite(evade))return false;
    *out=!target||evade>=1||status==4||((busted||bailed)&&!ready);return true;
}
bool mw_pursuit_owner_finish_task(MwPursuitOwner *s,const MwPursuitOwnerTail *p,float dt,MwPursuitOwnerCommands *out){
    if(!s||!p||!out||!isfinite(dt)||dt<=0||!isfinite(s->time_since_seen)||s->time_since_seen<0||
       !isfinite(s->hidden_time)||!isfinite(s->mode_timer)||!isfinite(s->cooldown_required)||s->cooldown_required<=7||
       !isfinite(s->evade_level)||!isfinite(s->pursuit_meter)||!isfinite(s->spawn_timer)||!isfinite(s->backup_timer)||s->status>4||
       !isfinite(p->actual_nearest_3d)||!isfinite(p->actual_target_speed_mps)||!isfinite(p->actual_bust_speed_mps)||
       !isfinite(p->hidden_multiplier)||p->hidden_multiplier<0||!isfinite(p->spawn_interval)||
       !isfinite(p->inner_distance)||!isfinite(p->middle_distance)||!isfinite(p->outer_distance)||
       (p->has_level&&(p->inner_distance<=15||p->middle_distance<=0||p->outer_distance<=p->middle_distance||single(100.0f*.2777777910232544f)==p->actual_bust_speed_mps)))return false;
    for(unsigned i=0;i<3;i++)if(!isfinite(p->actual_target_position[i]))return false;
    MwPursuitOwner next=*s;MwPursuitOwnerCommands commands={0};
    next.perp_in_sight=next.time_since_seen<7;
    if(p->has_perp){
        if((p->hidden_from_cars||p->hidden_from_helicopters)&&!next.perp_in_sight)
            next.hidden_time=fmaf(dt,p->has_level?p->hidden_multiplier:1,next.hidden_time);
        if(next.perp_in_sight){next.hidden_time=0;for(unsigned i=0;i<3;i++)next.last_known_position[i]=p->actual_target_position[i];}
    }
    float combined=single(next.time_since_seen+next.hidden_time);
    if(next.time_since_seen>7){
        float fraction=single(combined/next.cooldown_required);next.evade_level=fraction;next.pursuit_meter=-1;
        if(!next.cooldown_displayed){
            next.evade_level=0;
            if(next.mode_timer>2.5f){
                next.status=2;next.mode_timer=0;next.cooldown_displayed=true;next.backup_timer=0;next.force_heli_search=true;
                if(next.spawn_timer>p->spawn_interval)next.spawn_timer=p->spawn_interval;
                commands.cooldown_started=true;commands.report_cooldown_infraction=p->is_player;
            }
        }else{
            if(fraction<.05000000074505806f)next.evade_level=.05000000074505806f;
            else if(fraction>=1){next.status=4;next.evade_level=1;commands.notify_player_evaded=p->is_player&&p->has_player_hud;}
        }
    }else{
        if(next.time_since_seen>.28999999165534973f){
            float scaled=single(next.time_since_seen*.0714285746216774f);
            float value=single(-.5f-scaled);if(value<-1)value=-1;if(value>-.5f)value=-.5f;next.pursuit_meter=value;
        }else if(p->has_level){
            float distance=p->actual_nearest_3d;next.pursuit_meter=0;
            if(distance>p->middle_distance){
                float numerator=single(distance-p->middle_distance),denominator=single(p->outer_distance-p->middle_distance);
                float value=single(single(numerator/denominator)*.4000000059604645f);
                value=single(-.10000000149011612f-value);if(value<-.5f)value=-.5f;if(value>-.10000000149011612f)value=-.10000000149011612f;
                next.pursuit_meter=value;
            }else if(distance<p->inner_distance&&p->actual_target_speed_mps<=single(70.0f*.4470272660255432f)){
                float numerator=single(p->inner_distance-distance),denominator=single(p->inner_distance-15.0f);
                float close=single(numerator/denominator);if(close<0)close=0;if(close>1)close=1;
                float upper=single(100.0f*.2777777910232544f);
                float slow=single(single(upper-p->actual_target_speed_mps)/single(upper-p->actual_bust_speed_mps));
                if(slow<0)slow=0;
                if(slow>1)slow=1;
                float meter=fmaf(close,.30000001192092896f,single(slow*.699999988079071f));
                next.pursuit_meter=fmaf(meter,.4000000059604645f,.10000000149011612f);
            }
        }
        if(next.cooldown_displayed){
            next.evade_level=single(next.evade_level*.9300000071525574f);
            if(next.evade_level<.05000000074505806f)next.evade_level=.05000000074505806f;
            if(next.mode_timer>2.5f){next.force_heli_search=false;next.mode_timer=0;next.cooldown_displayed=false;next.status=0;}
        }else next.evade_level=0;
    }
    float remaining=single(next.cooldown_required-combined);if(remaining<0)remaining=0;
    float maximum=single(next.cooldown_required-7);if(remaining>maximum)remaining=maximum;next.cooldown_remaining=remaining;
    if(next.busted||next.bailed)next.evade_level=0;
    if(!isfinite(next.hidden_time)||!isfinite(combined)||!isfinite(next.evade_level)||!isfinite(next.cooldown_remaining))return false;
    *s=next;*out=commands;return true;
}
