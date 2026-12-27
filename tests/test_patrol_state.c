#include "mw_patrol_state.h"
#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void tick(MwPatrolState *s,const MwPursuitOwnerLevel *level,
                 unsigned ticks,float speed,float distance,bool seen,bool hiding)
{
    while(ticks--)assert(mw_patrol_step(s,level,.125f,speed,distance,distance,seen,hiding));
}

static void test_level(const MwPursuitOwnerLevel *level)
{
    MwPursuitStartObservation incident={.has_perp=true,.actual_heat=1,
        .actual_world_seconds=1,.actual_last_traffic_hit_seconds=.125f};
    bool start;
    assert(mw_pursuit_check_start(&incident,&start)&&!start);
    incident.actual_target_visible=true;
    assert(mw_pursuit_check_start(&incident,&start)&&start);
    incident.actual_world_seconds=1.125f;
    assert(mw_pursuit_check_start(&incident,&start)&&!start);
    MwPatrolState close={0};
    assert(mw_patrol_begin(&close,level));
    /* Ordinary contact must not enable the special vehicle-state multiplier. */
    tick(&close,level,40,0,4.5f,true,false);
    assert(close.busted_timer==1.25f&&close.phase==MW_PATROL_CHASE);
    tick(&close,level,120,0,4.9f,true,false);
    assert(close.busted_timer==5&&close.phase==MW_PATROL_CHASE);
    tick(&close,level,1,0,2,true,false);
    assert(close.phase==MW_PATROL_BUSTED);
    MwPatrolState s={0};
    assert(mw_patrol_begin(&s,level));
    assert(!mw_patrol_begin(&s,level));
    assert(s.phase==MW_PATROL_CHASE&&s.owner.time_since_seen==-5);
    tick(&s,level,40,30,50,true,false);
    tick(&s,level,56,30,FLT_MAX,false,false);
    assert(s.phase==MW_PATROL_CHASE&&s.owner.time_since_seen==7);
    tick(&s,level,1,30,FLT_MAX,false,false);
    assert(s.phase==MW_PATROL_COOLDOWN&&s.owner.cooldown_displayed);
    assert(s.owner.cooldown_remaining==level->cooldown_required-7.125f);
    tick(&s,level,20,30,5,true,false);
    assert(s.phase==MW_PATROL_COOLDOWN);
    tick(&s,level,1,30,5,true,false);
    assert(s.phase==MW_PATROL_CHASE&&s.owner.time_since_seen==0);
    tick(&s,level,57,30,FLT_MAX,false,false);
    assert(s.phase==MW_PATROL_COOLDOWN);
    MwPatrolState hidden=s;
    tick(&s,level,(unsigned)(level->cooldown_required*8)-58,0,FLT_MAX,false,false);
    assert(s.phase==MW_PATROL_COOLDOWN&&s.owner.cooldown_remaining==.125f);
    tick(&s,level,1,0,FLT_MAX,false,false);
    assert(s.phase==MW_PATROL_ESCAPED&&s.owner.evade_level==1&&s.owner.cooldown_remaining==0);
    MwPatrolState saved=s;
    tick(&s,level,170,0,2,true,false);
    assert(!memcmp(&s,&saved,sizeof(s)));
    tick(&hidden,level,1,0,FLT_MAX,false,true);
    assert(hidden.owner.hidden_time==.125f*level->hidden_multiplier);
    assert(hidden.owner.cooldown_remaining<level->cooldown_required-7.25f);

    mw_patrol_reset(&s);
    assert(mw_patrol_begin(&s,level));
    tick(&s,level,160,0,15,true,false);
    tick(&s,level,160,level->bust_speed_kmh*.2777777910232544f,1,true,false);
    assert(s.busted_timer==0);
    for(unsigned i=0;i<200;i++)
        assert(mw_patrol_step(&s,level,.125f,0,3,FLT_MAX,true,false));
    assert(s.busted_timer==0);
    tick(&s,level,80,0,5,true,false);
    assert(s.busted_timer==2.5f);
    tick(&s,level,40,30,5,true,false);
    assert(s.busted_timer==0);
    tick(&s,level,160,0,5,true,false);
    assert(s.phase==MW_PATROL_CHASE&&s.busted_timer==5);
    tick(&s,level,1,0,5,true,false);
    assert(s.phase==MW_PATROL_BUSTED&&s.owner.busted&&s.owner.status==3);
    saved=s;
    tick(&s,level,300,30,FLT_MAX,false,false);
    assert(!memcmp(&s,&saved,sizeof(s)));
    mw_patrol_reset(&s);
    assert(mw_patrol_begin(&s,level));
    saved=s;
    MwPursuitOwnerLevel bad=*level;bad.cooldown_required=NAN;
    assert(!mw_patrol_step(&s,&bad,.125f,0,3,3,true,false));
    assert(!mw_patrol_step(&s,level,NAN,0,3,3,true,false));
    assert(!mw_patrol_step(&s,level,.125f,0,-1,3,true,false));
    assert(!memcmp(&s,&saved,sizeof(s)));
}

/* Frame rate changes should affect these gates only by a frame. */
static void test_rate(const MwPursuitOwnerLevel *level,unsigned fps)
{
    MwPatrolState s={0};
    float dt=1.f/fps;
    assert(mw_patrol_begin(&s,level));
    for(unsigned i=0;i<6*fps;i++)assert(mw_patrol_step(&s,level,dt,30,30,30,true,false));
    unsigned frames=0;
    while(s.phase==MW_PATROL_CHASE){
        assert(mw_patrol_step(&s,level,dt,30,FLT_MAX,FLT_MAX,false,false));
        frames++;
        assert(frames<=7*fps+1);
    }
    assert(s.phase==MW_PATROL_COOLDOWN&&frames>=7*fps);
    while(s.phase==MW_PATROL_COOLDOWN){
        assert(mw_patrol_step(&s,level,dt,30,FLT_MAX,FLT_MAX,false,false));
        frames++;
        assert(frames<=20*fps+1);
    }
    assert(s.phase==MW_PATROL_ESCAPED&&frames>=20*fps);
    mw_patrol_reset(&s);
    assert(mw_patrol_begin(&s,level));
    frames=0;
    while(s.phase==MW_PATROL_CHASE){
        assert(mw_patrol_step(&s,level,dt,0,2,2,true,false));
        frames++;
        assert(frames<=20*fps+1);
    }
    assert(s.phase==MW_PATROL_BUSTED&&frames>=20*fps);
}

static void test_roster(MwPursuitOwnerLevel level)
{
    level.engagement_range=40;
    level.num_required_to_evade=1;
    level.backup_trigger_count=1;
    level.backup_seconds=12;
    const float target[]={100,3,200};
    MwPursuitCopObservation cops[]={
        {.active=true,.has_pursuit_ai=true,.actual_position={100,9,200},.actual_time_since_seen=2},
        {.active=true,.has_pursuit_ai=true,.support_vehicle=true,
         .actual_position={100,3,209},.actual_time_since_seen=-.25f}};
    MwPatrolState s={0};
    assert(mw_patrol_begin(&s,&level));
    s.owner.time_since_seen=4;
    assert(mw_patrol_step_roster(&s,&level,.125f,0,cops,2,target,false));
    assert(s.owner.time_since_seen==-.25f&&s.owner.status==1);
    assert(s.owner.backup_timer==11.875f);
    MwPatrolState backup=s;
    MwPursuitOwnerLevel normal=level;
    normal.num_required_to_evade=5;
    for(unsigned i=0;i<95;i++)
        assert(mw_patrol_step_roster(&backup,&normal,.125f,30,cops,2,target,false));
    assert(backup.owner.status==1&&backup.owner.backup_timer==0);
    assert(mw_patrol_step_roster(&backup,&normal,.125f,30,cops,2,target,false));
    assert(backup.owner.status==0&&backup.owner.backup_timer==-.125f);
    assert(backup.engagement.num_required_to_evade==5);
    assert(s.engagement.fully_engaged==1&&s.engagement.within_engagement_mask==3);
    assert(fabsf(s.engagement.nearest_3d-6)<.001f&&fabsf(s.engagement.nearest_2d-9)<.001f);
    assert(!memcmp(s.owner.last_known_position,target,sizeof(target)));
    assert(s.busted_timer==.03125f);
    cops[1].destroyed=true;
    assert(mw_patrol_step_roster(&s,&level,.125f,0,cops,2,target,false));
    assert(s.engagement.nearest_2d==FLT_MAX&&s.busted_timer==0);
    MwPatrolState saved=s;
    cops[0].actual_time_since_seen=NAN;
    assert(!mw_patrol_step_roster(&s,&level,.125f,0,cops,2,target,false));
    assert(!memcmp(&saved,&s,sizeof(s)));
    for(unsigned i=0;i<60;i++)
        assert(mw_patrol_step_roster(&s,&level,.125f,0,NULL,0,target,false));
    assert(s.phase==MW_PATROL_COOLDOWN&&s.owner.backup_timer==0);
}

int main(int argc,char **argv)
{
    MwPursuitOwnerLevel first={.key=1,.inner_distance=35,.middle_distance=50,
        .outer_distance=151,.bust_speed_kmh=9,.cooldown_required=20,.hidden_multiplier=4,
        .spawn_interval=10};
    test_roster(first);
    test_level(&first);
    test_rate(&first,15);test_rate(&first,25);test_rate(&first,30);test_rate(&first,60);
    if(argc==2){
        FILE *f=fopen(argv[1],"rb");assert(f);
        unsigned char image[16384];
        size_t bytes=fread(image,1,sizeof image,f);
        assert(feof(f)&&!ferror(f));fclose(f);
        MwPursuitOwnerPack pack;
        assert(mw_pursuit_owner_pack_open(&pack,image,bytes));
        MwPatrolState chase={0};
        for(unsigned i=1;i<=pack.free_count;i++){
            MwPursuitOwnerLevel level;
            unsigned index;
            assert(mw_pursuit_owner_select(&pack,pack.escalation_key,(float)i,false,false,&level,&index));
            test_level(&level);
            if(i==1)assert(mw_patrol_begin(&chase,&level));
            tick(&chase,&level,1,0,1,true,false);
            assert(chase.owner.cooldown_required==level.cooldown_required&&chase.busted_timer==i*.03125f);
        }
        printf("%u free-roam pursuit profiles and in-chase escalation passed.\n",pack.free_count);
    }
    puts("Cooldown, reacquisition, hiding, escape, arrest, reset and rollback checks passed.");
    return 0;
}
