#include "mw_police_contact.h"
/* Included after the streamed-world, career and pursuit progress adapters.
   Do not serialize a live chase without its world. Commit the scored copy
   only at an admitted terminal transition. */
static uint64_t patrol_run;

static bool patrol_observe(const DriveState *player,float height,const MwPursuitOwnerLevel *level,
                           MwPursuitCopObservation *roster,bool *seen,float dt)
{
    *seen=false;
    const bool attached=patrol_active();
    bool can_show=true;
    if(attached&&!mw_pursuit_owner_can_show_busted(&patrol.state.owner,&can_show))return false;
    /* Publish a complete observation only after all streamed rays succeed. */
    MwPursuitSight next[MW_PATROL_TOTAL];
    bool visible[MW_PATROL_TOTAL]={0};
    memcpy(next,patrol.sight,sizeof(next));
    for(unsigned i=0;i<MW_PATROL_TOTAL;i++){
        const MwPursuitCar *cop=patrol.cars.actors+i;
        if(!cop->active)continue;
        MwPursuitSightObservation observation={
            .target_exists=true,.target_active=true,.has_perp=true,.has_level=true,
            .attached_pursuit=attached,.pursuit_meter_can_show_busted=can_show,
            .source_vision_near=level->vision_near,.source_vision_far=level->outer_distance,
            .actual_cop_position={cop->motion.z+road.origin[2],cop->height+road.origin[1],cop->motion.x+road.origin[0]},
            .actual_cop_forward={cosf(cop->motion.heading),0,sinf(cop->motion.heading)},
            .actual_target_position={player->z+road.origin[2],height+road.origin[1],player->x+road.origin[0]}
        };
        if(!mw_pursuit_sight_step(next+i,&observation,dt,mw_driving_app_pursuit_ray,
                                  source_player))return false;
        visible[i]=can_show&&next[i].time_since_seen<0;
        *seen|=visible[i];
        roster[i]=(MwPursuitCopObservation){.active=true,.has_pursuit_ai=true,
            .support_vehicle=i>=MW_PATROL_UNITS,.actual_time_since_seen=next[i].time_since_seen};
        memcpy(roster[i].actual_position,observation.actual_cop_position,sizeof(roster[i].actual_position));
    }
    memcpy(patrol.sight,next,sizeof(next));
    memcpy(patrol.visible,visible,sizeof(visible));
    return true;
}

static void patrol_finish(Screen *screen,bool escaped)
{
    const char *failure=career_playing&&!patrol_scoring?
        (escaped?"EVADED - RESULT NOT SAVED":"BUSTED - RESULT NOT SAVED"):NULL;
    if(patrol_scoring){
        MwPursuitProgressChange change;
        if(!mw_pursuit_progress_end(&patrol_score,&pursuit_progress_pack,patrol_run,
            patrol_score.last_event+1,escaped,patrol_score.duration,true,&change))
            failure="PURSUIT RESULT INVALID";
        else if(!pursuit_commit_runtime(&patrol_score))
            failure=pursuit_needs_promotion?"PURSUIT JOURNAL PENDING":"PURSUIT SAVE FAILED";
    }
    patrol_scoring=false;
    if(failure)snprintf(patrol.message,sizeof(patrol.message),"%s",failure);
    else if(escaped)snprintf(patrol.message,sizeof(patrol.message),"PURSUIT EVADED");
    else snprintf(patrol.message,sizeof(patrol.message),"BUSTED");
    patrol_escaped = escaped;
    patrol_busted = !escaped;
    patrol.grace=8;
    if(!escaped){
        bool locked=career_playing&&career_profile_loaded&&mw_impound_locked(&career_profile,career_profile.garage.selected);
        frontend_notice=failure?failure:locked?"BUSTED - CAR IMPOUNDED":"BUSTED";
        frontend_page=locked?FE_OWNED_CARS:career_playing?FE_SAFEHOUSE:FE_PAUSE;
        frontend_selected=0;*screen=MENU;
        source_player_spawn_pending=true;source_player_pose_ready=false;
    }
    memset(&patrol.cars,0,sizeof(patrol.cars));
    memset(patrol.damaged_generation,0,sizeof(patrol.damaged_generation));
    patrol.damaged=patrol.taken_out=0;
    mw_patrol_reset(&patrol.state);
    patrol.heat=1;patrol.elapsed=0;
}

typedef struct {
    StreamedDriveSurface surface;
    MwPursuitCar traffic[STREET_COUNT];
    unsigned count;
} PatrolRoad;

static int patrol_drive(void *ctx,DriveState *car,float *height,DriveInput input,float dt)
{
    PatrolRoad *r=ctx;
    input=mw_police_follow(car,*height,input,r->traffic,r->count);
    return streamed_patrol_step(&r->surface,car,height,input,dt);
}

static void patrol_update(Screen *screen,const DriveState *before,DriveState *car,float *height,
                          RoadPose *pose,float dt,bool traffic_hit)
{
    patrol.traffic_window=fmaxf(0,patrol.traffic_window-dt);
    if(*screen!=DRIVE||race_active()||profile_racing||opening_actors.running||
       !source_player||!traffic_world.data||!heat_profiles.data)return;
    if(patrol.grace>0){
        patrol.grace=fmaxf(0,patrol.grace-dt);
        if(!patrol.grace)patrol.message[0]=0;
        return;
    }
    if(traffic_hit)patrol.traffic_window=1;
    if(!police_visual.mesh.loaded){
        if(patrol.load_failed)return;
        C3D_FrameSync();
        if(!load_actor_visual(&police_visual,"COPMIDSIZE")){
            patrol.load_failed=true;
            snprintf(patrol.message,sizeof(patrol.message),"PATROL CAR LOAD FAILED");return;
        }
    }
    if(patrol.heat<1)patrol.heat=1;
    MwPursuitOwnerLevel level;unsigned index;
    if(!mw_pursuit_owner_select(&heat_profiles,heat_profiles.escalation_key,patrol.heat,false,false,&level,&index))return;
    bool chasing=patrol.state.phase==MW_PATROL_CHASE;
    if(patrol.state.level_key!=level.key)patrol.cars.engaged_mask=0;
    patrol.cars.searching=chasing&&!patrol.seen;
    patrol.cars.hold_dispatch=patrol.state.phase==MW_PATROL_COOLDOWN||
        (chasing&&patrol.state.owner.status==1&&patrol.state.owner.backup_timer>0);
    patrol.cars.spawn_interval=level.spawn_interval;
    PatrolRoad scene={.surface={&collision_world,&road}};
    MwPursuitCar *traffic=scene.traffic;
    for(unsigned i=0;i<STREET_COUNT;i++)
        if(street_cars[i].active)traffic[scene.count++]=street_body(street_cars+i);
    unsigned count=scene.count;
    MwPursuitCar previous[MW_PATROL_TOTAL];memcpy(previous,patrol.cars.actors,sizeof(previous));
    if(!mw_patrol_cars_step(&patrol.cars,&traffic_world,road.origin,car,*height,dt,chasing,
         chasing&&(index>=2||patrol.elapsed>=30),patrol_drive,&scene))return;
    if(count)mw_police_resolve_traffic(patrol.cars.actors,previous,MW_PATROL_UNITS,
        MW_PATROL_TOTAL,NULL,0,traffic,count);
    for(unsigned i=0;i<MW_PATROL_TOTAL;i++){
        const MwPursuitCar *cop=patrol.cars.actors+i;
        if(!cop->active||!previous[i].active){
            mw_pursuit_sight_start(patrol.sight+i);patrol.visible[i]=false;wheel_motion_reset(patrol.wheels+i);
        }else if(i<MW_PATROL_UNITS)
            (void)wheel_motion_update(&police_visual.rig,patrol.wheels+i,&previous[i].motion,&cop->motion);
    }
    bool damaged=false,cleared=false;
    int hit=mw_patrol_cars_hit(&patrol.cars,before,car,*height);
    if(hit>=0){
        patrol.hit_cop=true;
        patrol.hit_block |= hit>=MW_PATROL_UNITS;
        DriveState cop=patrol.cars.actors[hit].motion;
        /* A side-by-side patrol matching player speed isn't a hard strike. */
        float dx=cop.x-before->x,dz=cop.z-before->z;
        float vx=cop.speed*sinf(cop.heading)+cop.lateral_speed*cosf(cop.heading);
        float vz=cop.speed*cosf(cop.heading)-cop.lateral_speed*sinf(cop.heading);
        float rx=car->speed*sinf(car->heading)+car->lateral_speed*cosf(car->heading)-vx;
        float rz=car->speed*cosf(car->heading)-car->lateral_speed*sinf(car->heading)-vz;
        float closing=(rx*dx+rz*dz)/fmaxf(.001f,hypotf(dx,dz));
        /* Port policy: count a hard player-driven impact once per spawn.
           An officer ramming a stationary player earns no credit. */
        float toward=((rx+vx)*dx+(rz+vz)*dz)/fmaxf(.001f,hypotf(dx,dz));
        damaged=closing>=18 && toward>=18;
        cleared=damaged && hit>=MW_PATROL_UNITS && car->speed>=18 &&
            mw_patrol_cars_impact(&patrol.cars,hit,closing);
        bool changed=mw_driving_app_patrol_contact(source_player,dx,dz,vx,vz,cleared);
        if(changed)(void)source_player_sync(car,height,pose);
    }
    for(unsigned i=0;i<MW_PATROL_TOTAL;i++){
        float x,z;
        if(mw_police_stop(before,car,*height,previous+i,patrol.cars.actors+i,&x,&z)&&
           mw_driving_app_correct_contact(source_player,x,z))
            (void)source_player_sync(car,height,pose);
    }
    /* Resolve all moving units after the native player impulse, even if
       only the closest contact supplied this tick's impact event. */
    mw_police_resolve_traffic(patrol.cars.actors,NULL,MW_PATROL_UNITS,MW_PATROL_TOTAL,car,*height,traffic,count);
    /* Measure after impulse and separation. Removed blocks cannot arrest. */
    MwPursuitCopObservation roster[MW_PATROL_TOTAL]={0};bool seen;
    if(!patrol_observe(car,*height,&level,roster,&seen,dt))return;
    patrol.closing=false;
    for(unsigned i=0;i<MW_PATROL_UNITS;i++){
        const MwPursuitCar *cop=&patrol.cars.actors[i];
        if(!cop->active || !previous[i].active || !patrol.visible[i])continue;
        float old=hypotf(previous[i].motion.x-before->x,previous[i].motion.z-before->z);
        float now=hypotf(cop->motion.x-car->x,cop->motion.z-car->z);
        if(now<old)patrol.closing=true;
    }
    float speed=hypotf(car->speed,car->lateral_speed);
    if(hit>=0&&!cleared&&patrol.cars.actors[hit].active){
        const MwPursuitCar *unit=patrol.cars.actors+hit;
        if(fabsf(unit->height-*height)<1.5f){
            seen=true;
            roster[hit].actual_time_since_seen=0;
        }
    }
    patrol.seen=seen;
    if(!patrol_active()){
        bool start=false;
        MwPursuitStartObservation trigger={.has_perp=true,.actual_target_visible=seen,
            /* Relative clock preserves the source's strict one-second window. */
            .actual_world_seconds=1,.actual_last_traffic_hit_seconds=patrol.traffic_window,
            .actual_heat=patrol.heat,.actual_speed_mps=speed};
        if(!mw_pursuit_check_start(&trigger,&start)||(!start&&hit<0))return;
        if(!mw_patrol_begin(&patrol.state,&level))return;
        patrol_scoring=false;
        if(career_playing&&career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&
           world_state.bin==career_current_bin()&&pursuit_prepare_runtime()){
            patrol_score=pursuit_progress;
            patrol_scoring=mw_pursuit_progress_begin(&patrol_score,&patrol_run);
        }
    }
    if(damaged&&hit>=0){
        /* Rejected impact events leave the journal intact. Keep scoring the chase. */
        uint32_t generation=patrol.cars.generation[hit];
        uint64_t id=((uint64_t)generation<<32)|(unsigned)(hit+1);
        MwPursuitProgressChange change;
        if(patrol.damaged_generation[hit]!=generation){
            patrol.damaged_generation[hit]=generation;
            ++patrol.damaged;
            if(patrol_scoring)(void)mw_pursuit_progress_cop_damaged(&patrol_score,patrol_run,
               patrol_score.last_event+1,id,true,true,&change);
        }
        if(cleared){
            ++patrol.taken_out;
            /* The runtime currently deploys COPMIDSIZE only. */
            if(patrol_scoring)(void)mw_pursuit_progress_cop_destroyed(&patrol_score,&pursuit_progress_pack,
               patrol_run,patrol_score.last_event+1,id,0xbb9b2938u,index-1,level.key,
               true,true,0,&change);
        }
    }
    const float target[]={car->z+road.origin[2],*height+road.origin[1],car->x+road.origin[0]};
    if(chasing&&patrol.state.level_key==level.key)
        patrol.state.engagement.fully_engaged_evaded+=patrol.cars.departed;
    if(!mw_patrol_step_roster(&patrol.state,&level,dt,speed,roster,MW_PATROL_TOTAL,target,false))return;
    patrol.cars.engaged_mask|=patrol.state.engagement.within_engagement_mask;
    patrol.nearest=patrol.state.engagement.nearest_3d;
    patrol.elapsed+=dt;
    if(patrol_scoring){
        MwPursuitProgressChange change;
        if(!mw_pursuit_progress_tick(&patrol_score,&pursuit_progress_pack,patrol_run,
           patrol_score.last_event+1,dt,level.key,patrol.state.owner.status,true,true,0,&change))
            patrol_scoring=false;
    }
    if(patrol.state.phase==MW_PATROL_ESCAPED||patrol.state.phase==MW_PATROL_BUSTED){
        patrol_finish(screen,patrol.state.phase==MW_PATROL_ESCAPED);return;
    }
    if(patrol.state.phase==MW_PATROL_COOLDOWN){
        snprintf(patrol.message,sizeof(patrol.message),"COOLDOWN  %u SEC",(unsigned)ceilf(fmaxf(0,patrol.state.owner.cooldown_remaining)));
    }else{
        unsigned bin=career_playing?career_current_bin():1;
        float cap=bin>=14?2:bin>=10?3:bin>=6?4:5;
        (void)mw_pursuit_owner_heat(patrol.heat,dt,level.heat_divisor,
            level.source_heat_time[bin&&bin<=15?bin-1:14],1,cap,&patrol.heat);
        bool block=false;
        for(unsigned i=MW_PATROL_UNITS;i<MW_PATROL_TOTAL;i++)block|=patrol.cars.actors[i].active;
        if(patrol.state.busted_timer>0)
            snprintf(patrol.message,sizeof(patrol.message),"BUSTED  %u / 100",(unsigned)(patrol.state.busted_timer*20));
        else snprintf(patrol.message,sizeof(patrol.message),"%s",block?"POLICE ROADBLOCK":seen?"POLICE PURSUIT":"EVADING POLICE");
    }
}
