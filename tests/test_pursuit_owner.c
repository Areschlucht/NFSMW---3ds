#include "mw_pursuit_owner.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bool actual_world_hit,world_ready=true;static unsigned world_calls;
static bool actual_ray(void *context,const float from[4],const float to[4],unsigned mode,bool *hit){
    (void)context;assert(mode==3&&from[1]==.5f&&to[1]==.5f&&from[3]==1&&to[3]==1);world_calls++;
    if(!world_ready)return false;
    *hit=actual_world_hit;return true;
}
int main(int argc,char **argv){
    if(argc==2){
        FILE *f=fopen(argv[1],"rb");assert(f);unsigned char image[16384];size_t bytes=fread(image,1,sizeof(image),f);assert(feof(f)&&!ferror(f));fclose(f);
        MwPursuitOwnerPack pack;assert(mw_pursuit_owner_pack_open(&pack,image,bytes)&&pack.levels==21&&pack.free_count==10&&pack.race_count==10);
        for(unsigned heat=1;heat<=10;heat++)for(unsigned context=0;context<4;context++){
            MwPursuitOwnerLevel level;unsigned index;assert(mw_pursuit_owner_select(&pack,0xeec2271a,heat+.5f,context&1,context&2,&level,&index));assert(index==heat&&level.cooldown_required>7);
            if(heat==1&&!(context&1)){assert(level.key==0xe1a5ce21&&level.cooldown_required==20&&level.rep_per_bucket==100&&level.source_heat_time[14]==600);}
        }
        MwPursuitOwnerLevel level;unsigned index;assert(!mw_pursuit_owner_select(&pack,1,1,false,false,&level,&index));
        float heat;assert(mw_pursuit_owner_heat(1,.1f,1,600,1,2,&heat)&&heat>1&&heat<1.001f);
        assert(mw_pursuit_owner_heat(1,1200,1,600,1,2,&heat)&&heat==2);
    }
    MwPursuitSight sight;mw_pursuit_sight_start(&sight);assert(sight.time_since_seen==99&&sight.refresh_timer==0&&sight.cone_cosine==-.30000001192092896f);
    MwPursuitSightObservation view={.target_exists=true,.target_active=true,.has_perp=true,.attached_pursuit=true,.has_level=true,.pursuit_meter_can_show_busted=true,
        .source_vision_near=50,.source_vision_far=151,.actual_cop_forward={0,0,1},.actual_target_position={0,0,100}};
    assert(mw_pursuit_sight_step(&sight,&view,.1f,actual_ray,NULL)&&!world_calls);
    assert(mw_pursuit_sight_step(&sight,&view,.1f,actual_ray,NULL)&&!world_calls);
    assert(mw_pursuit_sight_step(&sight,&view,.1f,actual_ray,NULL)&&world_calls==1&&sight.time_since_seen==-.25f);
    bool visible;view.hidden_from_cars=true;actual_world_hit=true;
    assert(mw_pursuit_sight_can_see(&sight,&view,actual_ray,NULL,&visible)&&!visible&&sight.hidden_latch);
    unsigned calls=world_calls;actual_world_hit=false;
    assert(mw_pursuit_sight_can_see(&sight,&view,actual_ray,NULL,&visible)&&!visible&&world_calls==calls); /* Actual hiding latch remains until hiding clears. */
    view.hidden_from_cars=false;assert(mw_pursuit_sight_can_see(&sight,&view,actual_ray,NULL,&visible)&&visible&&!sight.hidden_latch);
    world_ready=false;MwPursuitSight previous=sight;
    assert(!mw_pursuit_sight_step(&sight,&view,.25f,actual_ray,NULL)&&!memcmp(&sight,&previous,sizeof(sight))); /* Failed world query cannot produce fake escape time. */
    world_ready=true;view.pursuit_meter_can_show_busted=false;calls=world_calls;
    assert(mw_pursuit_sight_can_see(&sight,&view,actual_ray,NULL,&visible)&&!visible&&world_calls==calls);
    /* Staggered dispatch and uneven frame times must retain each car's
       fractional sample time. Cooldown suppresses rays until the latch opens. */
    MwPursuitSight first,late;
    mw_pursuit_sight_start(&first);mw_pursuit_sight_start(&late);
    for(unsigned i=0;i<3;i++)
        assert(mw_pursuit_sight_step(&first,&view,.1f,actual_ray,NULL));
    assert(world_calls==calls&&first.time_since_seen>0);
    view.pursuit_meter_can_show_busted=true;
    for(unsigned i=0;i<2;i++){
        assert(mw_pursuit_sight_step(&first,&view,.1f,actual_ray,NULL));
        assert(mw_pursuit_sight_step(&late,&view,.1f,actual_ray,NULL));
    }
    assert(world_calls==calls+1&&first.time_since_seen==-.25f&&late.time_since_seen>0);
    assert(mw_pursuit_sight_step(&late,&view,.1f,actual_ray,NULL));
    assert(world_calls==calls+2&&late.time_since_seen==-.25f);
    view.target_active=false;assert(mw_pursuit_sight_step(&sight,&view,.1f,actual_ray,NULL)&&sight.refresh_timer==.25f&&sight.time_since_seen==.25f);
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
    float increment;
    assert(mw_pursuit_owner_bust_increment(false,true,false,true,0,false,.1f,1,2,14.99f,&increment)&&increment==.025f);
    assert(mw_pursuit_owner_bust_increment(false,true,false,true,0,false,.1f,1,2,15,&increment)&&increment==-.05f);
    assert(mw_pursuit_owner_bust_increment(false,true,false,true,0,true,.1f,1,2,1,&increment)&&increment==0);
    assert(mw_pursuit_owner_bust_increment(false,true,false,true,1,false,.1f,100,2,89,&increment)&&increment==.1f);
    assert(mw_pursuit_owner_bust_increment(false,false,false,true,1,false,.1f,0,2,1,&increment)&&increment==-.05f);
    s.busted=false;s.bailed=false;bool newly_busted;
    assert(mw_pursuit_owner_admit_bust(&s,5,&newly_busted)&&!newly_busted);
    assert(mw_pursuit_owner_admit_bust(&s,5.001f,&newly_busted)&&newly_busted&&s.busted&&s.status==3);
    assert(mw_pursuit_owner_admit_bust(&s,6,&newly_busted)&&!newly_busted);
    float timer=.2f;assert(mw_pursuit_owner_busted_timer(&timer,-.3f)&&timer==0);
    assert(mw_pursuit_owner_busted_timer(&timer,.4f)&&timer==.4f);
    MwPursuitOwner old=s;assert(!mw_pursuit_owner_finish_task(&s,&actual,NAN,&command)&&!memcmp(&s,&old,sizeof(s)));
    puts("source cooldown/latch/evasion/hidden acceleration/reacquisition/busted task/terminal owner: PASS");return 0;
}
