#include "mw_driving_app.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static MwDrivingBytes read_file(const char *p){FILE *f=fopen(p,"rb");assert(f);assert(!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0);rewind(f);void *b=malloc((size_t)n);assert(b&&fread(b,1,(size_t)n,f)==(size_t)n);fclose(f);return (MwDrivingBytes){b,(size_t)n};}
static unsigned effect_callbacks,blown_effects;
static float blown_time;
static MwDrivingApp *observed_app;
static void effects(void *context,const MwDrivingAppEffects *effect){
    (void)context;effect_callbacks++;
    float ray[4]={0,0,0,1};bool hit=true;
    assert(!mw_driving_app_pursuit_ray(observed_app,ray,ray,3,&hit)&&hit);
    MwDrivingTerrainView terrain={NULL,123};
    assert(!mw_driving_app_terrain(observed_app,&terrain)&&!terrain.triangles&&terrain.count==123);
    if(effect->engine_blown_event){assert(effect->story.blown&&effect->story.deadline==0);blown_effects++;blown_time=effect->source_time;}
}
static unsigned callbacks;static uint64_t events;static float last_time;
static void publish(void *context,const MwBodyWorldEvent *e,size_t count,float time){(void)context;assert(!count||e);assert(isfinite(time)&&time>last_time);last_time=time;callbacks++;events+=count;}
int main(int argc,char **argv){
    assert(argc==8||(argc==9&&!strcmp(argv[8],"--memory-profile")));char path[1024];
    snprintf(path,sizeof(path),"%s/events.nre",argv[1]);MwDrivingBytes nre=read_file(path),nws=read_file(argv[3]);
    MwEventCatalog catalog;assert(mw_event_catalog_open(&catalog,nre.data,nre.bytes));
    MwWorldState activation;assert(mw_world_state_open(&activation,nws.data,nws.bytes));
    WorldCollisionRuntime *collision=calloc(1,sizeof(*collision));void *arena=malloc(8*1024*1024);assert(collision&&arena);
    assert(!world_collision_runtime_open(collision,argv[2],arena,8*1024*1024));
    assert(!world_collision_runtime_bind_groups(collision,mw_world_state_group,&activation));
    uint16_t sections[WORLD_COLLISION_MAX_ASSOCIATIONS];for(uint32_t i=0;i<collision->association_count;i++)sections[i]=collision->associations[i].section;
    assert(!world_collision_runtime_activate(collision,sections,collision->association_count,NULL));
    MwDrivingAppConfig config={.asset_root=argv[1],.profile=argv[4],.bounds=argv[5],
        .physical_key=(uint32_t)strtoul(argv[6],NULL,16),.model_key=(uint32_t)strtoul(argv[7],NULL,16),
        .entity_id=1,.collision=collision,.activation=&activation,.limits={16384,1024,4096,16384,256},.events=publish,.effects=effects};
    MwDrivingApp *app=NULL;char error[192];
    /* Runtime resolves the exact physical profile through the staged catalog. */
    config.profile=NULL;config.bounds=NULL;config.model_key=0;
    bool memory_profile=argc==9;MwDrivingAppProfile profile={0};
    if(memory_profile){
        MwDrivingBytes *views[]={&profile.runtime,&profile.wheels,&profile.mechanical,&profile.body_spec,&profile.owner};
        const char *extensions[]={"nvr","ndp","mmp","nbs","nvp"};
        for(unsigned i=0;i<5;i++){
            snprintf(path,sizeof(path),"%s/physics/%s.%s",argv[1],argv[4],extensions[i]);*views[i]=read_file(path);
        }
        config.vehicle_profile=&profile;
        /* Failures identify the actual car packet, not player save metadata.
           Repeated rejected opens must leave no live output or borrowed data. */
        unsigned char *body_bytes=(unsigned char *)profile.body_spec.data;
        body_bytes[0]^=1;
        assert(mw_driving_app_open(&app,&config,error,sizeof(error))==MW_DRIVING_APP_ASSET&&!app);
        assert(strstr(error,"Invalid car body profile")&&strstr(error,".nbs"));
        body_bytes[0]^=1;
        unsigned char *owner_bytes=(unsigned char *)profile.owner.data;
        owner_bytes[0]^=1;
        assert(mw_driving_app_open(&app,&config,error,sizeof(error))==MW_DRIVING_APP_ASSET&&!app);
        assert(strstr(error,"Invalid car owner profile")&&strstr(error,".nvp"));
        owner_bytes[0]^=1;
        profile.wheels.bytes--;
        assert(mw_driving_app_open(&app,&config,error,sizeof(error))==MW_DRIVING_APP_ASSET&&!app);
        profile.wheels.bytes++;
    }
    assert(mw_driving_app_open(&app,&config,error,sizeof(error))==0);
    if(memory_profile){
        /* The assembled source bytes must not remain borrowed by live ticks. */
        free((void *)profile.runtime.data);free((void *)profile.wheels.data);free((void *)profile.mechanical.data);
        free((void *)profile.body_spec.data);free((void *)profile.owner.data);memset(&profile,0,sizeof(profile));
    }
    observed_app=app;
    float ray_from[4]={0,0,0,1};bool ray_hit=true;
    assert(!mw_driving_app_pursuit_ray(app,ray_from,ray_from,3,&ray_hit)&&ray_hit);
    MwDrivingTerrainView terrain={NULL,123};
    assert(!mw_driving_app_terrain(app,&terrain)&&!terrain.triangles&&terrain.count==123);
    float offset[3];assert(mw_driving_app_model_offset(app,offset));
    MwEventDefinition event;MwEventNode start;assert(mw_event_catalog_find(&catalog,0xf7e4440a,&event)&&mw_event_catalog_node(&catalog,event.start,&start));
    float native[3]={-start.position[1],start.position[2],start.position[0]},sine,cosine;
    assert(mw_player_source_sincos(start.rotation*.017453292519943295f,&sine,&cosine));
    float spawn_forward[3]={-sine,0,cosine};bool hit=false;float height=0;
    assert(mw_driving_app_ground_native(app,native,true,&hit,&height)&&hit&&height>100);
    MwOriginalRigidBody cloned;MwVehicleBodyInitialization cloned_init;
    assert(mw_driving_app_clone_reset(app,native,spawn_forward,&cloned,&cloned_init));
    assert(cloned.position[1]>height&&cloned_init.dimension[1]>0);
    assert(mw_driving_app_spawn_event(app,&catalog,0xf7e4440a,0));
    MwDrivingAppView before;assert(mw_driving_app_view(app,&before));assert(before.motion.height>100);
    assert(mw_driving_app_terrain(app,&terrain)&&terrain.triangles&&terrain.count==before.world.triangles);
    for(unsigned i=0;i<3;i++)ray_from[i]=before.motion.body_matrix_native[12+i];
    ray_from[1]+=10;float ray_to[4];memcpy(ray_to,ray_from,sizeof(ray_to));ray_to[1]+=1;
    assert(mw_driving_app_pursuit_ray(app,ray_from,ray_to,3,&ray_hit));
    ray_hit=true;collision->ready=false;
    assert(!mw_driving_app_pursuit_ray(app,ray_from,ray_to,3,&ray_hit)&&ray_hit);
    MwDrivingTerrainView retained=terrain;
    assert(!mw_driving_app_terrain(app,&terrain)&&terrain.triangles==retained.triangles&&terrain.count==retained.count);
    collision->ready=true;
    const float invalid[3]={NAN,0,0},forward[3]={0,0,1};assert(!mw_driving_app_spawn_native(app,invalid,forward,0));
    MwDrivingAppView after;assert(mw_driving_app_view(app,&after)&&!memcmp(&before,&after,sizeof(before)));
    unsigned impact_count=0;
    MwImpactContact impact;
    float maximum_speed=0,maximum_displacement=0;
    for(unsigned i=0;i<1500;i++){
        MwVehicleRuntimeInput input={0};if(i>=120&&i<480)input.throttle=.3f;
        else if(i>=480&&i<600)input.brake=.5f;
        else if(i>=600&&i<900){input.throttle=.25f;input.steering=.15f;}
        else if(i>=900&&i<1020){input.throttle=.2f;input.steering=.3f;input.handbrake=1;}
        else if(i>=1020&&i<1200){input.throttle=.3f;input.steering=-.15f;}
        else if(i>=1200)input.brake=1;
        MwDrivingAdvance result=mw_driving_app_advance(app,&input,mw_driving_backend_step_seconds(),1);
        if(result.status||result.completed_ticks!=1){fprintf(stderr,"tick%u failed %s\n",i,mw_driving_app_error(app));return 2;}
        if(mw_driving_app_take_impact(app,&impact)){
            assert(impact.magnitude>0 && impact.magnitude<=1);
            ++impact_count;
            assert(!mw_driving_app_take_impact(app,&impact));
        }
        MwDrivingAppView moving;assert(mw_driving_app_view(app,&moving));
        assert(mw_driving_app_terrain(app,&terrain)&&terrain.count==moving.world.triangles);
        for(size_t t=0;t<terrain.count;t++)assert(isfinite(terrain.triangles[t].point0[1]));
        if(moving.absolute_speed>maximum_speed)maximum_speed=moving.absolute_speed;
        float squared=0;for(unsigned axis=0;axis<3;axis++){
            float delta=moving.motion.body_matrix_native[12+axis]-before.motion.body_matrix_native[12+axis];squared+=delta*delta;
        }
        float distance=sqrtf(squared);if(distance>maximum_displacement)maximum_displacement=distance;
    }
    assert(mw_driving_app_view(app,&after));assert(after.ticks==1500&&callbacks==1500&&events==after.collision_events);
    float local[3]={0},point[3];assert(mw_driving_app_model_point(app,local,point));
    assert(point[0]==after.render_matrix_original[12]&&point[1]==after.render_matrix_original[14]&&point[2]==-after.render_matrix_original[13]);
    assert(mw_driving_app_refresh_world(app));
    assert(effect_callbacks==1500&&!blown_effects);
    MwDrivingStoryCommand command={MW_DRIVING_STORY_SABOTAGE,.1f};MwDrivingStoryReceipt receipt;
    assert(mw_driving_app_story_command(app,&command,&receipt)&&receipt.applied&&receipt.source_time==after.source_time);
    float deadline=receipt.deadline;
    assert(mw_driving_app_story_command(app,&command,&receipt)&&!receipt.applied&&receipt.deadline==deadline);
    command.delay_seconds=NAN;assert(!mw_driving_app_story_command(app,&command,&receipt));
    MwVehicleRuntimeInput gas={.throttle=1};
    for(unsigned i=0;i<60;i++){
        MwDrivingAdvance step=mw_driving_app_advance(app,&gas,mw_driving_backend_step_seconds(),1);
        assert(step.status==MW_DRIVING_OK&&step.completed_ticks==1);
    }
    MwDrivingAppView blown;assert(mw_driving_app_view(app,&blown));
    assert(blown.story.blown&&blown.story.deadline==0&&blown.engine_throttle==0&&blown.engine_blown_events==1);
    assert(blown_effects==1&&blown_time>=deadline&&effect_callbacks==1560);
    (void)mw_driving_app_take_impact(app,&impact);
    assert(mw_driving_app_correct_contact(app,-.5f,.25f));
    MwDrivingAppView shifted;assert(mw_driving_app_view(app,&shifted));
    assert(fabsf(shifted.motion.drive.x-blown.motion.drive.x+.5f)<.001f);
    assert(fabsf(shifted.motion.drive.z-blown.motion.drive.z-.25f)<.001f);
    assert(mw_driving_app_patrol_contact(app,1,0,blown.native_velocity[2]-10,0,false));
    assert(mw_driving_app_take_impact(app,&impact)&&impact.car&&impact.magnitude>0);
    assert(!mw_driving_app_take_impact(app,&impact));
    printf("{\"audio_impacts\":%u,",impact_count);
    printf("\"ticks\":%llu,\"events\":%llu,\"last_event_time\":%.9g,\"wall_contacts\":%llu,\"maximum_speed_mps\":%.9g,\"maximum_displacement_m\":%.9g,\"safe_respawn_rejection\":true,\"exact_staged_assets\":true,\"engine_blown_once\":true,\"memory_profile\":%s}\n",(unsigned long long)blown.ticks,(unsigned long long)events,last_time,(unsigned long long)blown.world.wall_contacts,(double)maximum_speed,(double)maximum_displacement,memory_profile?"true":"false");
    mw_driving_app_close(app);world_collision_runtime_close(collision);free(collision);free(arena);free((void*)nre.data);free((void*)nws.data);return 0;
}
