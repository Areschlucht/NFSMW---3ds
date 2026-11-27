#include "mw_pursuit_owner.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
int main(void){
    /* Actual owner observations are fixtures. A large distance alone never
       supplies visibility or starts the lost-sight clock in this consumer. */
    MwPursuitOwner s={.cooldown_required=60,.spawn_timer=20};
    MwPursuitOwnerTail actual={.has_level=true,.has_perp=true,.is_player=true,.has_player_hud=true,
        .hidden_multiplier=2,.spawn_interval=2,.inner_distance=35,.middle_distance=50,.outer_distance=201,
        .actual_nearest_3d=10000,.actual_bust_speed_mps=5*.2777777910232544f,.actual_target_speed_mps=20,
        .actual_target_position={12,34,56}};
    MwPursuitOwnerCommands command;
    assert(mw_pursuit_owner_finish_task(&s,&actual,.1f,&command));
    assert(s.perp_in_sight&&!s.cooldown_displayed&&!s.evade_level&&!command.cooldown_started);
    s.time_since_seen=7;s.mode_timer=3;
    assert(mw_pursuit_owner_finish_task(&s,&actual,.1f,&command));assert(!s.perp_in_sight&&!s.cooldown_displayed);
    s.time_since_seen=7.01f;s.mode_timer=2.5f;
    assert(mw_pursuit_owner_finish_task(&s,&actual,.1f,&command));assert(!s.cooldown_displayed&&!s.evade_level);
    s.mode_timer=2.5001f;
    assert(mw_pursuit_owner_finish_task(&s,&actual,.1f,&command));
    assert(s.status==2&&s.cooldown_displayed&&s.force_heli_search&&s.mode_timer==0&&s.spawn_timer==2&&s.evade_level==0);
    assert(command.cooldown_started&&command.report_cooldown_infraction&&!command.notify_player_evaded);
    s.time_since_seen=59.99f;
    assert(mw_pursuit_owner_finish_task(&s,&actual,.1f,&command)&&s.status==2&&!command.notify_player_evaded);
    s.time_since_seen=60;
    assert(mw_pursuit_owner_finish_task(&s,&actual,.1f,&command)&&s.status==4&&s.evade_level==1&&command.notify_player_evaded);
    bool ended;assert(mw_pursuit_owner_should_end(true,s.evade_level,s.status,false,false,true,&ended)&&ended);
    /* Actual hiding is an original admitted perpetrator observation, not an
       automatic reward merely for distance or a cosmetic hiding glyph. */
    s=(MwPursuitOwner){.time_since_seen=50,.cooldown_required=60,.cooldown_displayed=true,.status=2};
    actual.hidden_from_cars=true;
    for(unsigned i=0;i<49;i++)assert(mw_pursuit_owner_finish_task(&s,&actual,.1f,&command));
    assert(s.status==2&&!command.notify_player_evaded);
    assert(mw_pursuit_owner_finish_task(&s,&actual,.1f,&command));
    /* f32 accumulation may need the next actual task boundary to meet60. */
    if(s.status!=4)assert(mw_pursuit_owner_finish_task(&s,&actual,.1f,&command));
    assert(s.status==4&&command.notify_player_evaded);
    /* Source reacquisition mode latch: decay while displayed, then clear only
       after the actual mode timer passes2.5 seconds. */
    s=(MwPursuitOwner){.time_since_seen=0,.cooldown_required=60,.cooldown_displayed=true,.evade_level=.8f,.status=2,.mode_timer=2.5f};
    actual.hidden_from_cars=false;
    assert(mw_pursuit_owner_finish_task(&s,&actual,.1f,&command));assert(s.cooldown_displayed&&s.status==2&&s.evade_level<.8f);
    s.mode_timer=2.6f;assert(mw_pursuit_owner_finish_task(&s,&actual,.1f,&command));assert(!s.cooldown_displayed&&!s.force_heli_search&&s.status==0);
    s.busted=true;s.evade_level=.9f;assert(mw_pursuit_owner_finish_task(&s,&actual,.1f,&command)&&s.evade_level==0);
    float timer=.2f;assert(mw_pursuit_owner_busted_timer(&timer,-.3f)&&timer==0);
    assert(mw_pursuit_owner_busted_timer(&timer,.4f)&&timer==.4f);
    MwPursuitOwner old=s;assert(!mw_pursuit_owner_finish_task(&s,&actual,NAN,&command)&&!memcmp(&s,&old,sizeof(s)));
    puts("source cooldown/latch/evasion/hidden acceleration/reacquisition/busted task/terminal owner: PASS");return 0;
}
