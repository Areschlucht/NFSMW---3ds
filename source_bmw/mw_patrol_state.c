#include "mw_patrol_state.h"
#include <math.h>

void mw_patrol_reset(MwPatrolState *state)
{
    if(state)*state=(MwPatrolState){0};
}

static bool bind_level(MwPatrolState *state,const MwPursuitOwnerLevel *level)
{
    if(!level||!isfinite(level->bust_speed_kmh)||level->bust_speed_kmh<=0||
       level->bust_speed_kmh>=100||!isfinite(level->cooldown_required)||level->cooldown_required<=7||
       !isfinite(level->hidden_multiplier)||level->hidden_multiplier<0||
       !isfinite(level->spawn_interval)||!isfinite(level->inner_distance)||
       !isfinite(level->middle_distance)||!isfinite(level->outer_distance)||
       level->inner_distance<=15||level->middle_distance<=0||
       level->outer_distance<=level->middle_distance)return false;
    if(level->key!=state->level_key){
        if(!mw_pursuit_owner_lock_level(&state->owner,&state->engagement,level))return false;
        state->level_key=level->key;
    }
    return state->level_key!=0;
}

bool mw_patrol_begin(MwPatrolState *state,const MwPursuitOwnerLevel *level)
{
    if(!state||state->phase!=MW_PATROL_IDLE)return false;
    MwPatrolState next={.phase=MW_PATROL_CHASE};
    mw_pursuit_owner_start(&next.owner,&next.engagement);
    if(!bind_level(&next,level))return false;
    next.owner.cooldown_remaining=next.owner.cooldown_required-7;
    *state=next;
    return true;
}

static bool step(MwPatrolState *state,const MwPursuitOwnerLevel *level,
                    float dt,float speed_mps,float nearest_3d,float nearest_2d,
                    bool seen,bool hiding,const MwPursuitCopObservation *cops,
                    size_t count,const float target[3])
{
    if(!state||!isfinite(dt)||dt<=0||!isfinite(speed_mps)||speed_mps<0||
       !isfinite(nearest_3d)||nearest_3d<0||!isfinite(nearest_2d)||nearest_2d<0)
        return false;
    if(state->phase==MW_PATROL_ESCAPED||state->phase==MW_PATROL_BUSTED)return true;
    if(state->phase!=MW_PATROL_CHASE&&state->phase!=MW_PATROL_COOLDOWN)return false;
    MwPatrolState next=*state;
    if(!bind_level(&next,level))return false;
    MwPursuitOwner *owner=&next.owner;
    owner->mode_timer+=dt;
    if(target){
        /* Count down an existing call before observing this frame. A new
           call gets its full source duration. Cooldown cancels it in the tail. */
        if(owner->status==1){
            owner->backup_timer=fmaxf(0,owner->backup_timer-dt);
            if(owner->backup_timer==0){
                owner->status=0;
                next.engagement.fully_engaged_evaded=0;
                next.engagement.num_required_to_evade=level->num_required_to_evade;
            }
        }
        if(!mw_pursuit_owner_observe_cops(owner,&next.engagement,cops,count,target,true,
             level->engagement_range,level->backup_seconds,dt))return false;
        nearest_3d=next.engagement.nearest_3d;
        nearest_2d=next.engagement.nearest_2d;
    }else{
        owner->time_since_seen+=dt;
        bool allow_reacquire;
        if(!mw_pursuit_owner_can_show_busted(owner,&allow_reacquire))return false;
        if(seen&&allow_reacquire&&owner->time_since_seen>0)owner->time_since_seen=0;
    }
    const float threshold=level->bust_speed_kmh*.2777777910232544f;
    MwPursuitOwnerTail input={
        .has_level=true,.has_perp=true,.is_player=true,.has_player_hud=true,
        .hidden_from_cars=hiding,.hidden_multiplier=level->hidden_multiplier,
        .spawn_interval=level->spawn_interval,.inner_distance=level->inner_distance,
        .middle_distance=level->middle_distance,.outer_distance=level->outer_distance,
        .actual_nearest_3d=nearest_3d,.actual_bust_speed_mps=threshold,
        .actual_target_speed_mps=speed_mps
    };
    if(target)for(unsigned i=0;i<3;i++)input.actual_target_position[i]=target[i];
    MwPursuitOwnerCommands commands;
    if(!mw_pursuit_owner_finish_task(owner,&input,dt,&commands))return false;

    /* Only ordinary, controllable driving frames are admitted here. Scripted
       invulnerability and cinematic arrest rules belong to the story owner. */
    float increment;
    bool arrested;
    if(!mw_pursuit_owner_bust_increment(owner->busted,owner->perp_in_sight,
          owner->bailed,true,0,false,dt,speed_mps,threshold,nearest_2d,&increment)||
       !mw_pursuit_owner_busted_timer(&next.busted_timer,increment)||
       !mw_pursuit_owner_admit_bust(owner,next.busted_timer,&arrested))return false;
    if(arrested)next.phase=MW_PATROL_BUSTED;
    else if(commands.notify_player_evaded)next.phase=MW_PATROL_ESCAPED;
    else next.phase=owner->cooldown_displayed?MW_PATROL_COOLDOWN:MW_PATROL_CHASE;
    *state=next;
    return true;
}

bool mw_patrol_step(MwPatrolState *state,const MwPursuitOwnerLevel *level,
    float dt,float speed,float nearest,float arrest,bool seen,bool hiding)
{
    return step(state,level,dt,speed,nearest,arrest,seen,hiding,NULL,0,NULL);
}

bool mw_patrol_step_roster(MwPatrolState *state,const MwPursuitOwnerLevel *level,
    float dt,float speed,const MwPursuitCopObservation *cops,size_t count,
    const float target[3],bool hiding)
{
    return target&&step(state,level,dt,speed,0,0,false,hiding,cops,count,target);
}
