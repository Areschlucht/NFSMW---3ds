/* Reuse the private-input world harness's checked file reader and source
   initialization dependencies, never its simulation callbacks or fake ground. */
#define main standalone_world_reference_main
#include "test_driving_world.c"
#undef main
#include "mw_driving_batch.h"
typedef struct {MwDrivingBackend backend;MwDrivingWorld *world;MwDrivingSession session;MwVehicleBodyInitialization initial;float constructor[3];} BatchFixture;
static BatchFixture fixtures[2];
static uint64_t dynamic_count,static_count;static unsigned drains;
static void batch_publish(void *ctx,const MwBodyObjectResolved *events,size_t count,const MwVehicleRuntimeOutput *out,size_t actors,float time){
    (void)ctx;assert(out&&actors==2&&isfinite(time));drains++;
    assert(fixtures[0].backend.ticks==drains&&fixtures[1].backend.ticks==drains);
    for(size_t i=0;i<count;i++){assert(isfinite(events[i].event.force));if(events[i].event.object_a&&events[i].event.object_b)dynamic_count++;else static_count++;}
}
int main(int argc,char **argv){
    assert(argc==6);char directory[1024];snprintf(directory,sizeof(directory),"%s/physics",argv[1]);
    MwDrivingBytes nvr=profile_file(directory,"m3gtre46careerstart","nvr"),ndp=profile_file(directory,"m3gtre46careerstart","ndp"),mmp=profile_file(directory,"m3gtre46careerstart","mmp"),bnd=profile_file(directory,"bmwm3gtre46","bnd"),nbs=profile_file(directory,"m3gtre46careerstart","nbs"),nvp=profile_file(directory,"m3gtre46careerstart","nvp"),grid=profile_file(directory,"world-grid","carp"),surfaces=profile_file(directory,"surfaces","nds"),activation=read_file(argv[3]);
    char nre_path[1024];snprintf(nre_path,sizeof(nre_path),"%s/events.nre",argv[1]);MwDrivingBytes nre=read_file(nre_path);
    MwEventCatalog catalog;MwEventDefinition event;MwEventNode start;assert(mw_event_catalog_open(&catalog,nre.data,nre.bytes)&&mw_event_catalog_find(&catalog,0xf7e4440a,&event)&&mw_event_catalog_node(&catalog,event.start,&start));
    MwVehicleBodySpec spec;MwVehicleSourceParams sp;MwVehicleSourceContext source;
    assert(mw_vehicle_body_spec_open(&spec,nbs.data,nbs.bytes)&&mw_vehicle_source_params_open(&sp,nvp.data,nvp.bytes)&&mw_vehicle_source_context_init(&source,&sp));
    WorldCollisionRuntime *collision=calloc(1,sizeof(*collision));void *arena=malloc(8*1024*1024);assert(collision&&arena);
    assert(!world_collision_runtime_open(collision,argv[2],arena,8*1024*1024));MwWorldState ws;assert(mw_world_state_open(&ws,activation.data,activation.bytes));assert(!world_collision_runtime_bind_groups(collision,mw_world_state_group,&ws));
    uint16_t sections[WORLD_COLLISION_MAX_ASSOCIATIONS];for(uint32_t i=0;i<collision->association_count;i++)sections[i]=collision->associations[i].section;assert(!world_collision_runtime_activate(collision,sections,collision->association_count,NULL));
    float sine,cosine;assert(mw_player_source_sincos(start.rotation*.017453292519943295f,&sine,&cosine));float forward[3]={-sine,0,cosine};MwDrivingBatchActor defs[2]={0};
    for(unsigned i=0;i<2;i++){
        BatchFixture *f=fixtures+i;MwDrivingAssets assets={.runtime=nvr,.wheels=ndp,.mechanical=mmp,.bounds=bnd,.model_key=word(bnd.data)};memcpy(assets.collision_box_pad,spec.collision_box_pad,12);assert(mw_driving_backend_open(&f->backend,&assets));
        MwDrivingWorldConfig wc={.collision=collision,.activation=&ws,.grid=grid,.surfaces=surfaces,.backend=&f->backend,.spec=spec,.limits={16384,1024,4096,16384,256},.entity_id=i+1,.publish=publish};assert(!mw_driving_world_open(&f->world,&wc));
        MwVehicleGroundPlacementInput p={.position={-start.position[1],start.position[2],start.position[0]},.halfextent_y=f->backend.params.body.halfextent[1],.mass=f->backend.params.body.mass,.gravity=spec.gravity,.has_suspension=true};memcpy(p.forward,forward,12);
        for(unsigned j=0;j<3;j++)p.position[j]+=forward[j]*i*3.2f;
        memcpy(f->constructor,p.position,12);
        MwPhysicsContactVector mounts[4];mw_physics_contact_mounts(&f->backend.params.wheels.dimensions,f->backend.params.wheels.track_width,f->backend.params.wheels.front_axle,f->backend.params.wheels.wheel_base,p.halfextent_y,mounts);
        for(unsigned j=0;j<4;j++){p.wheel_local[j][0]=mounts[j].x;p.wheel_local[j][1]=mounts[j].y;p.wheel_local[j][2]=mounts[j].z;}
        for(unsigned j=0;j<2;j++){p.spring_stiffness_lb_inches[j]=f->backend.params.wheels.axles[j].spring_stiffness;p.ride_height_inches[j]=f->backend.params.wheels.axles[j].ride_height_inches;}
        MwVehicleBodyConstruction c={.physical=f->backend.params.body,.simable_type=1,.active=true};memcpy(c.position,p.position,12);memcpy(c.local_cg,spec.local_cg,12);memcpy(c.drag,spec.drag,12);memcpy(c.angular_drag,spec.angular_drag,12);assert(mw_vehicle_spawn_matrix(forward,NULL,c.matrix));MwOriginalRigidBody body;assert(mw_vehicle_body_construct(&c,&body,&f->initial));
        MwVehicleGroundPlacementHooks height;MwVehicleGroundPlacement pose;assert(mw_driving_world_placement_hooks(f->world,&height)&&mw_vehicle_ground_placement(&p,&height,&pose)&&pose.grounded&&mw_vehicle_body_place(&body,&f->initial,1,pose.matrix,pose.position));
        MwVehicleSourceContext actor_source=source;
        if(i){actor_source.driver_class=3;actor_source.player_present=false;actor_source.settings_present=false;
            actor_source.input_player_behavior_present=false;actor_source.ai_controls_present=true;
            actor_source.suspension_human_ai_present=false;actor_source.human_ai_is_player_steering=false;}
        MwPhysicsTransmissionEngineStepState engine;assert(mw_driving_backend_engine_construct(&f->backend,&engine)&&mw_driving_backend_start(&f->backend,&body,&engine,mw_driving_backend_step_seconds()));MwDrivingSessionFrame seed;MwDrivingSessionHooks hooks;assert(!mw_driving_world_seed(f->world,&f->initial,&actor_source,&seed)&&mw_driving_world_hooks(f->world,&hooks)&&mw_driving_session_open(&f->session,&f->backend,&spec,&seed,&hooks));
        defs[i]=(MwDrivingBatchActor){.session=&f->session,.world=f->world,.source_index=(uint8_t)(i?13:5),.constructor_rank=(uint8_t)i,.constructor_radius=f->initial.radius,.owner={.mass=f->backend.params.body.mass,.simable_type=1,.entity_id=i+1,.body_class=MW_BODY_OBJECT_VEHICLE,.object_collisions_enabled=true},.vehicle={.is_player=i==0,.suspension_present=true}};memcpy(defs[i].constructor_position,f->constructor,12);
    }
    MwDrivingBytes reactions=read_file(argv[4]);MwBodyObjectReactions reaction;
    assert(mw_body_object_reactions_open(&reaction,reactions.data,reactions.bytes)&&reaction.collection_key==0x71b9af3du);
    MwDrivingBytes bindings=read_file(argv[5]);MwBodyObjectReactionBindings binding;
    assert(mw_body_object_reaction_bindings_open(&binding,bindings.data,bindings.bytes)&&binding.ai_collection_key==0xa6abc921u);
    MwDrivingBatchConfig cfg={.actors=defs,.count=2,.event_capacity=4096,.pair_event_capacity=4096,.publish=batch_publish};MwDrivingBatch *batch=NULL;assert(mw_driving_batch_open(&batch,&cfg));
    MwBodyObjectReactions wrong=reaction;wrong.collection_key^=1;
    assert(mw_driving_batch_goal_reactions(batch,1,&binding,0,0x08d0d8a7u,&wrong)==-1);
    assert(!mw_driving_batch_vehicle(batch,1)->player_reactions_present);
    assert(mw_driving_batch_goal_reactions(batch,1,&binding,0,0x08d0d8a7u,&reaction)==1);
    assert(mw_driving_batch_vehicle(batch,1)->player_reactions_present);
    assert(mw_driving_batch_goal_reactions(batch,1,&binding,0x08d0d8a7u,0x08d0d8a7u,NULL)==0);
    MwDrivingWorldStats saved_world[2];MwDrivingSessionFrame saved_session[2];
    for(unsigned i=0;i<2;i++){assert(mw_driving_world_stats(fixtures[i].world,saved_world+i));saved_session[i]=fixtures[i].session.committed;}
    MwBodyObjectOwner *changed=mw_driving_batch_owner(batch,1);assert(changed&&changed->last_penetration==0);changed->invulnerable_state=1;
    MwVehicleRuntimeState saved[2]={fixtures[0].backend.state,fixtures[1].backend.state};MwVehicleRuntimeInput invalid[2]={{0},{.steering=NAN}};MwDrivingBatchAdvance rejected=mw_driving_batch_advance(batch,invalid,2,mw_driving_backend_step_seconds(),1);
    assert(rejected.status==MW_DRIVING_SOURCE_REJECTED&&!rejected.completed_ticks&&!drains&&!published_ticks);for(unsigned i=0;i<2;i++)assert(!memcmp(saved+i,&fixtures[i].backend.state,sizeof(*saved)));
    assert(changed->last_penetration==0);changed->invulnerable_state=0;
    for(unsigned i=0;i<2;i++){MwDrivingWorldStats stats;assert(mw_driving_world_stats(fixtures[i].world,&stats));
        assert(stats.ticks==saved_world[i].ticks&&stats.events==saved_world[i].events&&stats.cache_rebuilds==saved_world[i].cache_rebuilds);
        assert(!memcmp(saved_session+i,&fixtures[i].session.committed,sizeof(*saved_session)));}
    MwVehicleRuntimeInput input[2]={0};
    for(unsigned i=0;i<600;i++){
        input[0].throttle=i>60?.25f:0;input[1].brake=i>60?1:0;
        MwDrivingBatchAdvance result=mw_driving_batch_advance(batch,input,2,i?mw_driving_backend_step_seconds():0,1);
        if(result.status||result.completed_ticks!=1){fprintf(stderr,"batch tick%u refused%d\n",i,result.status);return 2;}
    }
    assert(drains==600&&dynamic_count&&!published_ticks);printf("{\"ticks\":600,\"dynamic_events\":%llu,\"static_events\":%llu,\"rollback\":true,\"shared_drain\":true}\n",(unsigned long long)dynamic_count,(unsigned long long)static_count);
    mw_driving_batch_close(batch);for(unsigned i=0;i<2;i++){mw_driving_session_close(&fixtures[i].session);mw_driving_world_close(fixtures[i].world);mw_driving_backend_close(&fixtures[i].backend);}world_collision_runtime_close(collision);free(collision);free(arena);
    MwDrivingBytes files[]={nvr,ndp,mmp,bnd,nbs,nvp,grid,surfaces,activation,nre,reactions,bindings};for(unsigned i=0;i<sizeof(files)/sizeof(*files);i++)free((void*)files[i].data);return 0;
}
