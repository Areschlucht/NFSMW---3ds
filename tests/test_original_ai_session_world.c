#define main standalone_world_reference_main
#include "test_driving_world.c"
#undef main
#include "mw_original_ai_session.h"
typedef struct {MwDrivingSession *session;unsigned observations;bool reject_tail;} Observation;
static bool observe(void *context,const MwVehicleRuntimeState *state,
 const MwVehicleSourceContext *owner,const MwVehicleRuntimeInput *raw,
 MwOriginalRaceAISteeringInput *out,bool *staging){
 Observation *c=context;c->observations++;
 assert(c->session->trial_active&&!mw_driving_session_behavior(c->session,NULL));
 *out=(MwOriginalRaceAISteeringInput){.desired_speed=10,.maximum_steering=.125f,
  .seconds=raw->seconds,.drive_flags=7,.source_tick=100,.driver_class=owner->driver_class,
  .input_present=true,.suspension_present=true,.collision_body_present=true,.transmission_present=true};
 memcpy(out->position,state->body.position,12);memcpy(out->forward,state->body.orientation+8,12);
 for(unsigned i=0;i<3;i++)out->destination[i]=out->position[i]-100*out->forward[i];
 *staging=false;return true;
}
static Observation observation;
static bool late_tail(void *context,const MwVehicleRuntimeState *state,
 const MwVehicleRuntimeOutput *out,const MwDrivingSessionFrame *frame,const MwChassisTailOutput *tail){
 (void)context;(void)state;(void)out;(void)frame;(void)tail;return !observation.reject_tail;
}
int main(int argc,char **argv){
 assert(argc==4);char directory[1024],events_path[1024];snprintf(directory,sizeof(directory),"%s/physics",argv[1]);
 snprintf(events_path,sizeof(events_path),"%s/events.nre",argv[1]);
 MwDrivingBytes nvr=profile_file(directory,"m3gtre46careerstart","nvr"),ndp=profile_file(directory,"m3gtre46careerstart","ndp"),
  mmp=profile_file(directory,"m3gtre46careerstart","mmp"),bnd=profile_file(directory,"bmwm3gtre46","bnd"),
  nbs=profile_file(directory,"m3gtre46careerstart","nbs"),nvp=profile_file(directory,"m3gtre46careerstart","nvp"),
  grid=profile_file(directory,"world-grid","carp"),surfaces=profile_file(directory,"surfaces","nds"),
  activation=read_file(argv[3]),nre=read_file(events_path);
 MwVehicleBodySpec spec;MwVehicleSourceParams params;MwVehicleSourceContext owner;
 assert(mw_vehicle_body_spec_open(&spec,nbs.data,nbs.bytes)&&mw_vehicle_source_params_open(&params,nvp.data,nvp.bytes)&&mw_vehicle_source_context_init(&owner,&params));
 owner.driver_class=3;owner.player_present=false;owner.settings_present=false;
 owner.input_player_behavior_present=false;owner.ai_controls_present=true;
 owner.suspension_human_ai_present=false;owner.human_ai_is_player_steering=false;
 MwDrivingBackend backend={0};MwDrivingAssets assets={.runtime=nvr,.wheels=ndp,.mechanical=mmp,.bounds=bnd,.model_key=word(bnd.data)};
 memcpy(assets.collision_box_pad,spec.collision_box_pad,12);assert(mw_driving_backend_open(&backend,&assets));
 WorldCollisionRuntime *collision=calloc(1,sizeof(*collision));void *arena=malloc(8*1024*1024);assert(collision&&arena);
 MwWorldState ws;assert(!world_collision_runtime_open(collision,argv[2],arena,8*1024*1024)&&mw_world_state_open(&ws,activation.data,activation.bytes));
 assert(!world_collision_runtime_bind_groups(collision,mw_world_state_group,&ws));
 uint16_t sections[WORLD_COLLISION_MAX_ASSOCIATIONS];for(uint32_t i=0;i<collision->association_count;i++)sections[i]=collision->associations[i].section;
 assert(!world_collision_runtime_activate(collision,sections,collision->association_count,NULL));
 MwDrivingWorld *world=NULL;MwDrivingWorldConfig wc={.collision=collision,.activation=&ws,.grid=grid,.surfaces=surfaces,
  .backend=&backend,.spec=spec,.limits={16384,1024,4096,16384,256},.entity_id=1,.publish=publish};
 assert(!mw_driving_world_open(&world,&wc));
 MwEventCatalog catalog;MwEventDefinition event;MwEventNode start;
 assert(mw_event_catalog_open(&catalog,nre.data,nre.bytes)&&mw_event_catalog_find(&catalog,0xf7e4440a,&event)&&mw_event_catalog_node(&catalog,event.start,&start));
 float sine,cosine;assert(mw_player_source_sincos(start.rotation*.017453292519943295f,&sine,&cosine));
 MwVehicleGroundPlacementInput placement={.position={-start.position[1],start.position[2],start.position[0]},
  .forward={-sine,0,cosine},.halfextent_y=backend.params.body.halfextent[1],.mass=backend.params.body.mass,.gravity=spec.gravity,.has_suspension=true};
 MwPhysicsContactVector mounts[4];mw_physics_contact_mounts(&backend.params.wheels.dimensions,backend.params.wheels.track_width,
  backend.params.wheels.front_axle,backend.params.wheels.wheel_base,placement.halfextent_y,mounts);
 for(unsigned i=0;i<4;i++){placement.wheel_local[i][0]=mounts[i].x;placement.wheel_local[i][1]=mounts[i].y;placement.wheel_local[i][2]=mounts[i].z;}
 for(unsigned i=0;i<2;i++){placement.spring_stiffness_lb_inches[i]=backend.params.wheels.axles[i].spring_stiffness;placement.ride_height_inches[i]=backend.params.wheels.axles[i].ride_height_inches;}
 MwVehicleBodyConstruction construction={.physical=backend.params.body,.simable_type=1,.active=true};
 memcpy(construction.position,placement.position,12);memcpy(construction.local_cg,spec.local_cg,12);memcpy(construction.drag,spec.drag,12);memcpy(construction.angular_drag,spec.angular_drag,12);
 assert(mw_vehicle_spawn_matrix(placement.forward,NULL,construction.matrix));MwOriginalRigidBody body;MwVehicleBodyInitialization initial;
 assert(mw_vehicle_body_construct(&construction,&body,&initial));MwVehicleGroundPlacementHooks height;MwVehicleGroundPlacement pose;
 assert(mw_driving_world_placement_hooks(world,&height)&&mw_vehicle_ground_placement(&placement,&height,&pose)&&pose.grounded&&mw_vehicle_body_place(&body,&initial,1,pose.matrix,pose.position));
 MwPhysicsTransmissionEngineStepState engine;assert(mw_driving_backend_engine_construct(&backend,&engine)&&mw_driving_backend_start(&backend,&body,&engine,0));
 backend.state.engine.mechanical.gear_slot=2;
 MwDrivingSessionFrame seed;MwDrivingSessionHooks hooks;MwDrivingSession session={0};
 assert(!mw_driving_world_seed(world,&initial,&owner,&seed)&&mw_driving_world_hooks(world,&hooks));hooks.after_tail=late_tail;
 assert(mw_driving_session_open(&session,&backend,&spec,&seed,&hooks));observation.session=&session;
 MwOriginalRaceAIControls controls={0};MwOriginalRaceAIDriverState driver;
 assert(mw_original_race_ai_driver_init(&driver,false,&controls,false,false));MwOriginalAISession behavior={0};
 MwVehicleSourceContext saved_owner=session.committed.source;session.committed.source.input_player_behavior_present=true;
 assert(!mw_original_ai_session_bind(&behavior,&session,&driver,observe,&observation));session.committed.source=saved_owner;
 assert(mw_original_ai_session_bind(&behavior,&session,&driver,observe,&observation));
 MwVehicleRuntimeInput input={0};MwOriginalRaceAIDriverState saved_driver=driver;MwVehicleRuntimeState saved=backend.state;
 MwDrivingSessionFrame saved_frame=session.committed;observation.reject_tail=true;
 MwDrivingAdvance result=mw_driving_session_advance(&session,&input,mw_driving_backend_step_seconds(),1);
 assert(result.status==MW_DRIVING_SOURCE_REJECTED&&result.completed_ticks==0&&observation.observations==1);
 assert(!memcmp(&saved_driver,&driver,sizeof(driver))&&!memcmp(&saved,&backend.state,sizeof(saved))&&!memcmp(&saved_frame,&session.committed,sizeof(saved_frame)));
 assert(!behavior.prepared&&!behavior.normalized&&!session.trial_active);
 observation.reject_tail=false;
 result=mw_driving_session_advance(&session,&input,0,1);
 assert(result.status==MW_DRIVING_OK&&result.completed_ticks==1&&observation.observations==2);
 assert(backend.state.engine.mechanical.gear_slot==0&&result.last.gear_event.accepted&&result.last.gear_event.previous_gear==2&&result.last.gear_event.new_gear==0);
 assert(driver.reversing_speed&&!behavior.prepared&&!behavior.normalized&&published_ticks==1);
 for(unsigned i=0;i<60;i++){
  result=mw_driving_session_advance(&session,&input,mw_driving_backend_step_seconds(),1);
  assert(result.status==MW_DRIVING_OK&&result.completed_ticks==1&&!result.last.gear_event.accepted);
 }
 assert(mw_original_ai_session_unbind(&behavior,&session)&&!session.behavior.prepare);
 printf("{\"ticks\":61,\"observations\":%u,\"accepted_reverse\":true,\"late_rollback\":true,\"original_world\":true}\n",observation.observations);
 mw_driving_session_close(&session);mw_driving_world_close(world);mw_driving_backend_close(&backend);world_collision_runtime_close(collision);free(collision);free(arena);
 MwDrivingBytes files[]={nvr,ndp,mmp,bnd,nbs,nvp,grid,surfaces,activation,nre};for(unsigned i=0;i<sizeof(files)/sizeof(*files);i++)free((void *)files[i].data);
 return 0;
}
