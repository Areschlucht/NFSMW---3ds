/* Private-data integration fixture. Reuse checked asset readers, never fake
   world callbacks or the trajectory harness's source-owner update. */
#define main standalone_world_reference_main
#include "test_driving_world.c"
#undef main
#include "mw_original_ai_physics.h"
int main(int argc,char **argv){
 assert(argc==2);char directory[1024];snprintf(directory,sizeof(directory),"%s/physics",argv[1]);
 MwDrivingBytes nvr=profile_file(directory,"m3gtre46careerstart","nvr"),
  ndp=profile_file(directory,"m3gtre46careerstart","ndp"),mmp=profile_file(directory,"m3gtre46careerstart","mmp"),
  bnd=profile_file(directory,"bmwm3gtre46","bnd"),nbs=profile_file(directory,"m3gtre46careerstart","nbs"),
  nvp=profile_file(directory,"m3gtre46careerstart","nvp");
 MwVehicleBodySpec spec;MwVehicleSourceParams source_params;MwVehicleSourceContext owner;
 assert(mw_vehicle_body_spec_open(&spec,nbs.data,nbs.bytes)&&mw_vehicle_source_params_open(&source_params,nvp.data,nvp.bytes)&&mw_vehicle_source_context_init(&owner,&source_params));
 owner.driver_class=3;owner.player_present=false;owner.settings_present=false;
 owner.input_player_behavior_present=false;owner.ai_controls_present=true;
 owner.suspension_human_ai_present=false;owner.human_ai_is_player_steering=false;
 MwDrivingBackend backend;MwDrivingAssets assets={.runtime=nvr,.wheels=ndp,.mechanical=mmp,.bounds=bnd,.model_key=word(bnd.data)};
 memcpy(assets.collision_box_pad,spec.collision_box_pad,12);assert(mw_driving_backend_open(&backend,&assets));
 MwVehicleBodyConstruction construction={.physical=backend.params.body,.simable_type=1,.active=true};
 memcpy(construction.local_cg,spec.local_cg,12);memcpy(construction.drag,spec.drag,12);memcpy(construction.angular_drag,spec.angular_drag,12);
 const float forward[3]={0,0,1};assert(mw_vehicle_spawn_matrix(forward,NULL,construction.matrix));
 MwOriginalRigidBody body;MwVehicleBodyInitialization initial;
 assert(mw_vehicle_body_construct(&construction,&body,&initial));
 MwPhysicsTransmissionEngineStepState engine;
 assert(mw_driving_backend_engine_construct(&backend,&engine)&&mw_driving_backend_start(&backend,&body,&engine,mw_driving_backend_step_seconds()));
 backend.state.engine.mechanical.gear_slot=2;
 assert(mw_vehicle_source_owner_tick(&owner,&backend.state.body,true));
 MwOriginalRaceAIControls controls={0};MwOriginalRaceAIDriverState driver;
 assert(mw_original_race_ai_driver_init(&driver,false,&controls,false,false));
 MwOriginalRaceAISteeringInput input={.destination={0,0,-100},.forward={0,0,1},
  .desired_speed=10,.maximum_steering=.125f,.seconds=1.f/60,.drive_flags=7,.source_tick=100,
  .driver_class=3,.input_present=true,.suspension_present=true,.collision_body_present=true,.transmission_present=true};
 MwVehicleRuntimeInput raw={.source_time=1};MwOriginalAIPhysicsPlan plan;
 MwVehicleRuntimeState saved=backend.state;
 assert(mw_original_ai_physics_prepare(&driver,&input,false,&owner,&backend.params,&backend.state,&raw,&plan));
 MwVehicleRuntimeProduced produced;
 assert(mw_vehicle_source_produce(&owner,&backend.params,&backend.state,&plan.input,&produced));
 assert(mw_original_ai_physics_bind(&plan,&owner,&backend.state,&produced));
 assert(!memcmp(&backend.state,&saved,sizeof(saved)));
 assert(plan.gear_requested&&!plan.input.gear_requested&&produced.source_gear_requested&&produced.source_requested_gear==0);
 assert(produced.source_throttle==1&&produced.source_brake==0&&produced.gear_request_authorized);
 MwPhysicsTransmissionShiftState applied=plan.original_transmission;
 assert(mw_physics_transmission_commit_gear(&applied,(int)produced.source_requested_gear,backend.params.ratios,
  backend.params.powertrain.mechanical.gear_count,backend.params.powertrain.shift_speed));
 assert(applied.gear_slot==plan.resulting_transmission.gear_slot&&applied.clutch_state==plan.resulting_transmission.clutch_state&&applied.shift_delay==plan.resulting_transmission.shift_delay);
 puts("{\"source_profile\":\"m3gtre46careerstart\",\"source_producer_calls\":1,\"accepted_reverse\":true,\"live_engine_unchanged\":true,\"normalized_shift\":true}");
 mw_driving_backend_close(&backend);MwDrivingBytes files[]={nvr,ndp,mmp,bnd,nbs,nvp};
 for(unsigned i=0;i<sizeof(files)/sizeof(*files);i++)free((void *)files[i].data);
 return 0;
}
