#include "chase_camera.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static bool valid(const DriveState *car,float height)
{ return car && isfinite(car->x) && isfinite(car->z) && isfinite(car->heading) && isfinite(car->speed) && isfinite(car->lateral_speed) && isfinite(height); }
static void targets(const DriveState *car,float height,float heading,float eye[3],float at[3])
{
    float speed=fminf(fabsf(car->speed),65),distance=8.5f+speed*.035f,look=4.0f+speed*.035f;
    eye[0]=car->x-sinf(heading)*distance;eye[1]=height+3.8f+speed*.012f;eye[2]=car->z-cosf(heading)*distance;
    at[0]=car->x+sinf(car->heading)*look;at[1]=height+1;at[2]=car->z+cosf(car->heading)*look;
}
bool chase_reset(ChaseCamera *camera,const DriveState *car,float height)
{
    if (!camera || !valid(car,height)) return false;
    memset(camera,0,sizeof(*camera));camera->heading=car->heading;camera->fov=55+fminf(fabsf(car->speed)*.12f,8);
    targets(car,height,camera->heading,camera->eye,camera->target);camera->up[1]=1;camera->initialized=true;return true;
}
static void spring(float *position,float *velocity,float target,float rate,float dt,float decay)
{
    /* Exact critically damped spring for a constant target during this step. */
    float delta=*position-target,term=(*velocity+rate*delta)*dt;
    *position=target+(delta+term)*decay;*velocity=(*velocity-rate*term)*decay;
}
bool chase_bind_source(ChaseCamera *camera,const MwChaseAsset *asset,uint32_t ecar,unsigned mode,int view)
{
    if(!camera||!camera->initialized)return false;
    MwChaseSourceConfig c;if(!mw_chase_asset_vehicle(asset,ecar,mode,view,1,&c))return false;
    ChaseCamera next=*camera;next.source=c;
    if(!next.source_bound){memset(&next.source_motion,0,sizeof(next.source_motion));memset(&next.source_placement,0,sizeof(next.source_placement));}
    next.source_bound=true;
    *camera=next;return true;
}
bool chase_cycle_view(ChaseCamera *camera,const MwChaseAsset *asset)
{
    if(!camera||!camera->source_bound||camera->source.mode>CHASE_FAR)return false;
    unsigned next=(camera->source.mode+1)%4;
    int view=camera->source.cache.profile_index?3:0;
    if(!chase_bind_source(camera,asset,camera->source.ecar_key,next,view))return false;
    /* Never interpolate through the cabin. Close to far retains the live
       exterior springs. Other cuts initialize from the next physics pose. */
    if(next!=CHASE_FAR)camera->source_driver.initialized=false;
    return true;
}
static bool source_frame(ChaseCamera *camera,const float world[16],const float velocity[3],const float origin[3],float seconds,const ChaseSourceProviders *providers)
{
    if(!camera||!camera->initialized||!camera->source_bound||!world||!velocity||!origin||!providers||!isfinite(seconds)||seconds<=0||seconds>.1f)return false;
    for(unsigned a=0;a<16;a++)if(!isfinite(world[a]))return false;
    for(unsigned a=0;a<3;a++)if(!isfinite(velocity[a])||!isfinite(origin[a])||!isfinite(providers->dutch[a]))return false;
    if(!isfinite(providers->top_speed)||providers->top_speed<0||!isfinite(providers->collision_damping)||!isfinite(providers->drift)||!isfinite(providers->camera_scale))return false;
    ChaseCamera n=*camera;MwDriveCamera *driver=&n.source_driver;
    if(!mw_original_camera_profile_cache(&n.source.profile,n.source.cache.profile_index?3:0,providers->camera_scale,&n.source.cache))return false;
    bool first=!driver->initialized;
    if(first){
        /* The original constructor's no-transition branch starts every
           channel at zero with mode1, calls SetDesired(snap=true), and finally
           snaps values to targets. Existing-camera transitions remain open. */
        memset(driver,0,sizeof(*driver));driver->accel_lag=true;
        driver->last_grounded=providers->world_timer-8000u;
        driver->last_under_vehicle=providers->world_timer-6400u;
        driver->last_gear_change=providers->world_timer-6000u;
        driver->fov.mode=1;
        for(unsigned a=0;a<3;a++){driver->eye[a].mode=1;driver->look[a].mode=1;driver->forward[a].mode=1;driver->up[a].mode=1;}
        memset(&n.source_anchor,0,sizeof(n.source_anchor));
        memcpy(n.source_anchor.position,world+12,12);
        if(n.source.atan_table){for(unsigned i=0;i<257;i++)n.source_lens_table[i]=(uint16_t)(n.source.atan_table[i*2]|(unsigned)n.source.atan_table[i*2+1]<<8);}
        else mw_drive_camera_lens_table(n.source_lens_table);
    }
    n.source_anchor.top_speed=providers->top_speed;
    /* The constructor receives an already populated anchor. On admission,
       seed speed before Update so this adapter creates no fictitious impulse. */
    if(first){float squared=velocity[1]*velocity[1];squared=fmaf(velocity[0],velocity[0],squared);squared=fmaf(velocity[2],velocity[2],squared);n.source_anchor.speed=mw_gekko_sqrt_newton2(squared);}
    if(!mw_drive_camera_anchor_update(&n.source_anchor,world,velocity,seconds))return false;
    float parameter;MwOriginalCameraTuning tuning={0};
    if(!mw_original_camera_tuning_parameter(n.source_anchor.speed,&parameter)||!mw_original_camera_tuning_blend(&n.source.lower,&n.source.upper,parameter,&tuning))return false;
    if(!first&&!mw_drive_camera_channels(driver,&n.source_anchor,&tuning,(int)n.source.mode,providers->collision_damping,providers->drift,seconds))return false;
    if(first){
        for(unsigned a=0;a<3;a++){driver->eye[a].duration=tuning.scalar[0];driver->look[a].duration=tuning.scalar[1];driver->forward[a].duration=tuning.vector[9][a];driver->up[a].duration=tuning.vector[9][a];}
        driver->fov.duration=tuning.scalar[2];
    }
    driver->look_back=providers->look_back;
    MwDriveCameraSourceData data;mw_drive_camera_source_data(&data);
    MwDriveCameraDesiredInput input={.pov_type=(int)n.source.mode,.world_timer=providers->world_timer,.touching_ground=providers->touching_ground,.under_vehicle=providers->under_vehicle,.nos_engaged=providers->nos_engaged,.snap=first};
    memcpy(input.dutch,providers->dutch,12);
    float space[16];if(!mw_drive_camera_desired(driver,&n.source_anchor,&n.source.cache,&tuning,&data,&input,space))return false;
    MwDriveCameraPlacement placement;
    if(!mw_drive_camera_placement(driver,&n.source_anchor,(int)n.source.mode,providers->world_timer,providers->gear_changing,seconds,space,&placement)||!mw_drive_camera_look_at(placement.eye,placement.look,placement.up,n.source_view))return false;
    driver->initialized=true;
    n.eye[0]=placement.eye[0]-origin[0];n.eye[1]=placement.eye[2]-origin[1];n.eye[2]=-placement.eye[1]-origin[2];
    n.target[0]=placement.look[0]-origin[0];n.target[1]=placement.look[2]-origin[1];n.target[2]=-placement.look[1]-origin[2];
    n.up[0]=placement.up[0];n.up[1]=placement.up[2];n.up[2]=-placement.up[1];
    n.heading=atan2f(space[0],-space[1]);
    uint16_t raw_fov;MwOriginalCameraProjection projection;
    if(!mw_drive_camera_fov_turns(driver->fov.value,n.source_lens_table,&raw_fov)||!mw_original_camera_projection(raw_fov,400,240,240,1,1,1,&projection))return false;
    n.fov=projection.vertical_fov_degrees;
    /* Compatibility mirrors for inspection of the previously exposed stage.
       Numerical ownership stays in the original drive-camera state. */
    memcpy(n.source_placement.eye,driver->eye,sizeof(driver->eye));memcpy(n.source_placement.look,driver->look,sizeof(driver->look));n.source_placement.fov=driver->fov;n.source_placement.initialized=true;
    memcpy(n.source_motion.channel,driver->forward,sizeof(driver->forward));for(unsigned a=0;a<3;a++)n.source_motion.direction[a]=driver->forward[a].value;n.source_motion.initialized=true;
    *camera=n;return true;
}
bool chase_step_source(ChaseCamera *camera,const float world[16],const float velocity[3],const float origin[3],float seconds)
{
    if(!camera||!isfinite(seconds)||seconds<=0||seconds>.1f)return false;
    /* Compatibility provider baseline only. Real gameplay should use the live
       entrypoint with its actual WorldTimer, owner flags and query results. */
    double next_time=camera->source_adapter_time+(double)seconds;
    ChaseSourceProviders p={.world_timer=(uint32_t)fmod(next_time*4000.0,4294967296.0)};
    if(!source_frame(camera,world,velocity,origin,seconds,&p))return false;
    camera->source_adapter_time=next_time;return true;
}
bool chase_step_source_body_live(ChaseCamera *camera,const float b[16],const float v[3],const float origin[3],float seconds,const ChaseSourceProviders *providers)
{
    if(!b||!v)return false;
    float world[16]={b[10],-b[8],b[9],b[11],-b[2],b[0],-b[1],b[3],b[6],-b[4],b[5],b[7],b[14],-b[12],b[13],b[15]};
    float velocity[3]={v[2],-v[0],v[1]};
    return source_frame(camera,world,velocity,origin,seconds,providers);
}
bool chase_step_source_body(ChaseCamera *camera,const float b[16],const float v[3],const float origin[3],float seconds)
{
    if(!b||!v)return false;
    float world[16]={b[10],-b[8],b[9],b[11],-b[2],b[0],-b[1],b[3],b[6],-b[4],b[5],b[7],b[14],-b[12],b[13],b[15]};
    float velocity[3]={v[2],-v[0],v[1]};
    return chase_step_source(camera,world,velocity,origin,seconds);
}
bool chase_step(ChaseCamera *camera,const DriveState *car,float height,float seconds)
{
    if (!camera || !valid(car,height) || !isfinite(seconds) || seconds<=0 || seconds>.1f) return false;
    if (!camera->initialized) return chase_reset(camera,car,height);
    if(camera->source_bound){
        float s=sinf(car->heading),c=cosf(car->heading);
        float world[16]={s,-c,0,0,c,s,0,0,0,0,1,0,car->x,-car->z,height,1};
        float source_velocity[3]={s*car->speed+c*car->lateral_speed,-c*car->speed+s*car->lateral_speed,0};
        const float origin[3]={0,0,0};
        return chase_step_source(camera,world,source_velocity,origin,seconds);
    }
    {
        /* Legacy unbound camera for callers without source data. */
        float heading=car->heading;
        if (car->speed>3) heading+=atan2f(car->lateral_speed,car->speed)*.65f;
        float delta=remainderf(heading-camera->heading,6.283185307f);
        camera->heading=remainderf(camera->heading+delta*(1-expf(-5*seconds)),6.283185307f);
    }
    float eye[3],at[3];targets(car,height,camera->heading,eye,at);
    /* Velocity feed-forward prevents the follow spring falling meters behind
       at steady speed, while yaw and acceleration still settle smoothly. */
    float s=sinf(car->heading),c=cosf(car->heading);
    float vx=s*car->speed+c*car->lateral_speed,vz=c*car->speed-s*car->lateral_speed;
    eye[0]+=vx*.12f;eye[2]+=vz*.12f;
    at[0]+=vx*.10f;at[2]+=vz*.10f;
    float eye_decay=expf(-12*seconds),target_decay=expf(-18*seconds);
    for (unsigned a=0;a<3;++a) {
        spring(&camera->eye[a],&camera->velocity[a],eye[a],12,seconds,eye_decay);
        spring(&camera->target[a],&camera->target_velocity[a],at[a],18,seconds,target_decay);
    }
    camera->fov+=(55+fminf(fabsf(car->speed)*.12f,8)-camera->fov)*(1-expf(-3*seconds));
    return true;
}
