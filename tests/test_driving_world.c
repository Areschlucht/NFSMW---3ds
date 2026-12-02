#include "mw_driving_world.h"
#include "mw_event_catalog.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Real private-input integration harness. No fabricated ground/query/world
   callbacks: NWC grid admission, surfaces, contacts and constraints run through
   the actual static provider. Event publication records, rather than claims to
   implement, the game's remaining damage/audio/owner event consumers. */
static unsigned long long published_events,published_ticks;
static MwDrivingBytes read_file(const char *path){
    FILE *f=fopen(path,"rb");if(!f){fprintf(stderr,"cannot read %s\n",path);abort();}
    assert(!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0);rewind(f);
    void *data=malloc((size_t)n);assert(data&&fread(data,1,(size_t)n,f)==(size_t)n);
    assert(fgetc(f)==EOF&&!fclose(f));return (MwDrivingBytes){data,(size_t)n};
}
static uint32_t word(const void *data){const unsigned char *p=data;return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static MwDrivingBytes profile_file(const char *directory,const char *name,const char *extension){
    char path[1024];int n=snprintf(path,sizeof(path),"%s/%s.%s",directory,name,extension);
    assert(n>0&&(size_t)n<sizeof(path));return read_file(path);
}
static void publish(void *context,const MwBodyWorldEvent *events,size_t count,
    const MwVehicleRuntimeState *state,const MwVehicleRuntimeOutput *output){
    (void)context;(void)output;assert(state&&(!count||events));published_ticks++;
    for(size_t i=0;i<count;i++){
        assert(isfinite(events[i].force)&&events[i].force>0);
        for(unsigned j=0;j<3;j++)assert(isfinite(events[i].position[j])&&isfinite(events[i].normal[j]));
    }
    published_events+=count;
}
int main(int argc,char **argv){
    assert(argc==14);
    MwDrivingBytes grid=read_file(argv[2]),surfaces=read_file(argv[3]),
        nvr=profile_file(argv[4],argv[5],"nvr"),ndp=profile_file(argv[4],argv[5],"ndp"),
        mmp=profile_file(argv[4],argv[5],"mmp"),bounds=profile_file(argv[4],argv[6],"bnd"),
        nbs=read_file(argv[7]),nvp=read_file(argv[8]),nre=read_file(argv[9]),activation=read_file(argv[10]);
    MwVehicleBodySpec spec;assert(mw_vehicle_body_spec_open(&spec,nbs.data,nbs.bytes));
    MwVehicleSourceParams source_params;assert(mw_vehicle_source_params_open(&source_params,nvp.data,nvp.bytes));
    MwVehicleSourceContext source;assert(mw_vehicle_source_context_init(&source,&source_params));
    MwDrivingAssets assets={.runtime=nvr,.wheels=ndp,.mechanical=mmp,.bounds=bounds,.model_key=word(bounds.data)};
    memcpy(assets.collision_box_pad,spec.collision_box_pad,12);
    MwDrivingBackend backend={0};assert(mw_driving_backend_open(&backend,&assets));
    WorldCollisionRuntime *collision=calloc(1,sizeof(*collision));assert(collision);
    void *arena=malloc(8u*1024*1024);assert(arena);
    assert(world_collision_runtime_open(collision,argv[1],arena,8u*1024*1024)==0);
    MwWorldState world_state;assert(mw_world_state_open(&world_state,activation.data,activation.bytes));
    assert(world_collision_runtime_bind_groups(collision,mw_world_state_group,&world_state)==0);
    uint16_t sections[WORLD_COLLISION_MAX_ASSOCIATIONS];
    assert(collision->association_count<=WORLD_COLLISION_MAX_ASSOCIATIONS);
    for(uint32_t i=0;i<collision->association_count;i++)sections[i]=collision->associations[i].section;
    assert(world_collision_runtime_activate(collision,sections,collision->association_count,NULL)==0);
    MwDrivingWorld *world=NULL;
    MwDrivingWorldConfig config={.collision=collision,.activation=&world_state,.grid=grid,.surfaces=surfaces,
        .backend=&backend,.spec=spec,.limits={16384,1024,4096,16384,256},.entity_id=1,.publish=publish};
    int opened=mw_driving_world_open(&world,&config);
    if(opened){fprintf(stderr,"world open refused %d\n",opened);return 2;}
    MwEventCatalog catalog;MwEventDefinition event;MwEventNode start;
    uint32_t event_key=(uint32_t)strtoul(argv[11],NULL,16);
    assert(mw_event_catalog_open(&catalog,nre.data,nre.bytes)&&mw_event_catalog_find(&catalog,event_key,&event));
    assert(mw_event_catalog_node(&catalog,event.start,&start)&&(start.present&3)==3);
    float angle=start.rotation*0.017453292519943295f,sine,cosine;
    assert(mw_player_source_sincos(angle,&sine,&cosine));
    MwVehicleGroundPlacementInput placement={.position={-start.position[1],start.position[2],start.position[0]},
        .forward={-sine,0,cosine},.halfextent_y=backend.params.body.halfextent[1],
        .gravity=spec.gravity,.mass=backend.params.body.mass,.has_suspension=true};
    MwPhysicsContactVector mounts[4];
    mw_physics_contact_mounts(&backend.params.wheels.dimensions,backend.params.wheels.track_width,
        backend.params.wheels.front_axle,backend.params.wheels.wheel_base,
        backend.params.body.halfextent[1],mounts);
    for(unsigned i=0;i<4;i++){
        placement.wheel_local[i][0]=mounts[i].x;placement.wheel_local[i][1]=mounts[i].y;placement.wheel_local[i][2]=mounts[i].z;
    }
    for(unsigned i=0;i<2;i++){
        placement.spring_stiffness_lb_inches[i]=backend.params.wheels.axles[i].spring_stiffness;
        placement.ride_height_inches[i]=backend.params.wheels.axles[i].ride_height_inches;
    }
    MwVehicleBodyConstruction construction={.physical=backend.params.body,.simable_type=1,.active=true};
    memcpy(construction.local_cg,spec.local_cg,12);memcpy(construction.drag,spec.drag,12);
    memcpy(construction.angular_drag,spec.angular_drag,12);memcpy(construction.position,placement.position,12);
    assert(mw_vehicle_spawn_matrix(placement.forward,NULL,construction.matrix));
    MwOriginalRigidBody body;MwVehicleBodyInitialization initial;
    assert(mw_vehicle_body_construct(&construction,&body,&initial));
    MwVehicleGroundPlacementHooks height_hooks;MwVehicleGroundPlacement pose;
    assert(mw_driving_world_placement_hooks(world,&height_hooks));
    bool placed=mw_vehicle_ground_placement(&placement,&height_hooks,&pose);
    if(!placed||!pose.grounded){fprintf(stderr,"source terrain placement failed execution=%d center=%d queries=%u source=(%.8g %.8g %.8g)\n",
        placed,pose.center_hit,pose.query_count,placement.position[0],placement.position[1],placement.position[2]);return 3;}
    assert(mw_vehicle_body_place(&body,&initial,1,pose.matrix,pose.position));
    MwPhysicsTransmissionEngineStepState engine;
    assert(mw_driving_backend_engine_construct(&backend,&engine));
    assert(mw_driving_backend_start(&backend,&body,&engine,0));
    MwDrivingSessionFrame seed;int seeded=mw_driving_world_seed(world,&initial,&source,&seed);
    if(seeded){fprintf(stderr,"world seed refused %d\n",seeded);return 4;}
    MwDrivingSessionHooks session_hooks;assert(mw_driving_world_hooks(world,&session_hooks));
    float ray_from[4]={pose.position[0],pose.position[1]+10,pose.position[2],1};
    float ray_to[4]={pose.position[0],pose.position[1]+11,pose.position[2],1};
    bool ray_hit=true;
    assert(mw_driving_world_pursuit_ray(world,ray_from,ray_to,3,&ray_hit));
    ray_hit=true;collision->ready=false;
    assert(!mw_driving_world_pursuit_ray(world,ray_from,ray_to,3,&ray_hit)&&ray_hit);
    collision->ready=true;collision->arena_used++;
    assert(!mw_driving_world_pursuit_ray(world,ray_from,ray_to,3,&ray_hit)&&ray_hit);
    collision->arena_used--;
    MwWorldState saved_activation=world_state;world_state.bin++;
    assert(!mw_driving_world_pursuit_ray(world,ray_from,ray_to,3,&ray_hit)&&ray_hit);
    world_state=saved_activation;
    assert(!mw_driving_world_pursuit_ray(world,ray_from,ray_to,2,&ray_hit)&&ray_hit);
    assert(session_hooks.begin(session_hooks.context,&backend.actor,&backend.state,&seed));
    assert(!mw_driving_world_pursuit_ray(world,ray_from,ray_to,3,&ray_hit)&&ray_hit);
    session_hooks.abort(session_hooks.context);
    assert(mw_driving_world_pursuit_ray(world,ray_from,ray_to,3,&ray_hit));
    MwDrivingSession session={0};assert(mw_driving_session_open(&session,&backend,&spec,&seed,&session_hooks));
    FILE *csv=fopen(argv[13],"wb");assert(csv);
    fprintf(csv,"tick,time,x,y,z,vx,vy,vz,gear,rpm,contacts,steering,compression0,compression1,compression2,compression3,slip2,slip3,wall_contacts,body_contacts\n");
    unsigned ticks=(unsigned)strtoul(argv[12],NULL,10),grounded_ticks=0;assert(ticks&&ticks<=36000);
    double distance=0;float previous[3];memcpy(previous,backend.state.body.position,12);
    for(unsigned i=0;i<ticks;i++){
        MwVehicleRuntimeInput input={0};
        if(i>=120&&i<480)input.throttle=.3f;
        else if(i>=480&&i<600)input.brake=.5f;
        else if(i>=600&&i<900){input.throttle=.25f;input.steering=.15f;}
        else if(i>=900&&i<1020){input.throttle=.2f;input.steering=.3f;input.handbrake=1;}
        else if(i>=1020&&i<1200){input.throttle=.3f;input.steering=-.15f;}
        else if(i>=1200)input.brake=1;
        MwDrivingAdvance advance=mw_driving_session_advance(&session,&input,mw_driving_backend_step_seconds(),1);
        MwDrivingWorldStats stats;assert(mw_driving_world_stats(world,&stats));
        if(advance.status!=MW_DRIVING_OK||advance.completed_ticks!=1){
            fprintf(stderr,"tick%u rejected backend=%d world=%d position=(%.8g %.8g %.8g)\n",i,
                advance.status,stats.status,backend.state.body.position[0],backend.state.body.position[1],backend.state.body.position[2]);
            fclose(csv);return 5;
        }
        const MwOriginalRigidBody *b=&backend.state.body;
        for(unsigned j=0;j<3;j++)assert(isfinite(b->position[j])&&isfinite(b->velocity[j])&&isfinite(b->angular_velocity[j]));
        double dx=(double)b->position[0]-previous[0],dy=(double)b->position[1]-previous[1],dz=(double)b->position[2]-previous[2];
        distance+=sqrt(dx*dx+dy*dy+dz*dz);memcpy(previous,b->position,12);
        grounded_ticks+=backend.state.previous_contact_count!=0;
        fprintf(csv,"%u,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%u,%.9g,%u,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%llu,%u\n",
            i,backend.source_clock,b->position[0],b->position[1],b->position[2],b->velocity[0],b->velocity[1],b->velocity[2],
            backend.state.engine.mechanical.gear_slot,backend.state.engine.mechanical.reported_rpm,
            backend.state.previous_contact_count,backend.state.steering.angle_degrees,
            backend.state.wheels.wheels[0].compression,backend.state.wheels.wheels[1].compression,
            backend.state.wheels.wheels[2].compression,backend.state.wheels.wheels[3].compression,
            backend.state.wheels.wheels[2].tire.longitudinal_slip,backend.state.wheels.wheels[3].tire.longitudinal_slip,
            (unsigned long long)stats.wall_contacts,stats.body_contacts);
    }
    assert(!fclose(csv));MwDrivingWorldStats stats;assert(mw_driving_world_stats(world,&stats));
    assert(published_ticks==ticks&&backend.ticks==ticks&&stats.ticks==ticks);
    assert(grounded_ticks&&isfinite(distance));
    printf("{\"ticks\":%u,\"grounded_ticks\":%u,\"distance_m\":%.9g,\"events\":%llu,\"wall_contacts\":%llu,\"ground_contacts\":%llu,\"cache_rebuilds\":%llu,\"instances\":%zu,\"triangles\":%zu,\"static_world_only\":true}\n",
        ticks,grounded_ticks,distance,published_events,(unsigned long long)stats.wall_contacts,
        (unsigned long long)stats.ground_contacts,(unsigned long long)stats.cache_rebuilds,stats.instances,stats.triangles);
    mw_driving_session_close(&session);mw_driving_world_close(world);mw_driving_backend_close(&backend);
    world_collision_runtime_close(collision);free(collision);free(arena);
    MwDrivingBytes files[]={grid,surfaces,nvr,ndp,mmp,bounds,nbs,nvp,nre,activation};
    for(unsigned i=0;i<sizeof(files)/sizeof(files[0]);i++)free((void*)files[i].data);
    return 0;
}
