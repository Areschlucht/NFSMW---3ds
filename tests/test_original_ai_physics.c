#include "mw_original_ai_physics.h"
#include <assert.h>
#include <math.h>
#include <string.h>
static MwVehicleRuntimeProduced normalized(const MwOriginalAIPhysicsPlan *p){
 return (MwVehicleRuntimeProduced){.present=MW_RUNTIME_REQUIRED_PRODUCERS,
  .processed_controls_present=true,.source_throttle=p->input.throttle,
  .source_brake=p->input.brake,.source_handbrake=p->input.handbrake,.source_steering=p->input.steering};
}
int main(void){
 MwVehicleSourceContext owner={.ai_controls_present=true,.driver_class=3};
 MwVehicleRuntimeParams params={0};params.wheels.physical_key=42;
 params.powertrain.mechanical.gear_count=6;params.powertrain.shift_speed=.2f;
 const float ratios[6]={-3,0,3,2,1.5f,1};memcpy(params.ratios,ratios,sizeof(ratios));
 MwVehicleRuntimeState state={.physical_key=42};state.engine.mechanical.gear_slot=2;
 MwOriginalRaceAIControls controls={0};MwOriginalRaceAIDriverState driver;
 assert(mw_original_race_ai_driver_init(&driver,false,&controls,false,false));
 MwOriginalRaceAISteeringInput input={.destination={0,0,-100},.forward={0,0,1},
  .desired_speed=10,.maximum_steering=.075f,.seconds=1.f/60,.drive_flags=7,.source_tick=100,
  .driver_class=3,.input_present=true,.suspension_present=true,.collision_body_present=true,.transmission_present=true};
 MwVehicleRuntimeInput raw={.source_time=1,.nos_requested=true};
 MwOriginalAIPhysicsPlan plan;memset(&plan,0x55,sizeof(plan));
 MwVehicleRuntimeState before_state=state;MwOriginalRaceAIDriverState before_driver=driver;
 assert(mw_original_ai_physics_prepare(&driver,&input,false,&owner,&params,&state,&raw,&plan));
 assert(!memcmp(&state,&before_state,sizeof(state))&&!memcmp(&driver,&before_driver,sizeof(driver)));
 assert(plan.gear_requested&&plan.requested_gear==0&&plan.resulting_transmission.gear_slot==0);
 assert(plan.next_driver.reversing_speed&&plan.input.throttle==1&&plan.input.brake==0);
 assert(!plan.input.gear_requested&&plan.input.nos_requested&&plan.input.source_time==1);
 MwVehicleRuntimeProduced output=normalized(&plan);
 assert(mw_original_ai_physics_bind(&plan,&owner,&state,&output));
 assert(output.source_gear_requested&&output.source_requested_gear==0&&output.gear_request_authorized);
 /* One actual Physics request commit matches the feedback shadow exactly. */
 MwPhysicsTransmissionShiftState applied=plan.original_transmission;
 assert(mw_physics_transmission_commit_gear(&applied,(int)output.source_requested_gear,
  params.ratios,params.powertrain.mechanical.gear_count,params.powertrain.shift_speed));
 assert(applied.gear_slot==plan.resulting_transmission.gear_slot&&
  applied.clutch_state==plan.resulting_transmission.clutch_state&&applied.shift_delay==plan.resulting_transmission.shift_delay);
 MwVehicleRuntimeProduced saved_output=output;
 assert(!mw_original_ai_physics_bind(&plan,&owner,&state,&output)&&!memcmp(&output,&saved_output,sizeof(output)));
 /* A late steering rejection does not leak the already accepted shadow shift. */
 MwOriginalAIPhysicsPlan saved_plan=plan;driver.steering.adaptive.parameters.time_slice=0;
 assert(!mw_original_ai_physics_prepare(&driver,&input,false,&owner,&params,&state,&raw,&plan));
 assert(!memcmp(&plan,&saved_plan,sizeof(plan))&&!memcmp(&state,&before_state,sizeof(state)));
 owner.input_player_behavior_present=true;
 output=normalized(&plan);saved_output=output;
 assert(!mw_original_ai_physics_bind(&plan,&owner,&state,&output)&&!memcmp(&output,&saved_output,sizeof(output)));
 owner.input_player_behavior_present=false;state.engine.mechanical.gear_slot=3;
 assert(!mw_original_ai_physics_bind(&plan,&owner,&state,&output));state=before_state;
 output.source_throttle=.5f;assert(!mw_original_ai_physics_bind(&plan,&owner,&state,&output));
 /* No-shift forward plan does not create an engine request. */
 driver=before_driver;input.destination[2]=100;
 assert(mw_original_ai_physics_prepare(&driver,&input,false,&owner,&params,&state,&raw,&plan)&&!plan.gear_requested);
 output=normalized(&plan);assert(mw_original_ai_physics_bind(&plan,&owner,&state,&output)&&!output.source_gear_requested);
 raw.gear_requested=true;saved_plan=plan;
 assert(!mw_original_ai_physics_prepare(&driver,&input,false,&owner,&params,&state,&raw,&plan)&&!memcmp(&plan,&saved_plan,sizeof(plan)));
 return 0;
}
