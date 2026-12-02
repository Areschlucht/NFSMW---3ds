#include "mw_original_ai_physics.h"
#include <math.h>
#include <string.h>

typedef struct {
    const MwVehicleRuntimeParams *params;
    MwPhysicsTransmissionShiftState shift;
    bool accepted;
    unsigned requested;
} TransmissionTrial;
static bool ai_owner(const MwVehicleSourceContext *c){
    return c&&!c->input_player_behavior_present&&c->ai_controls_present&&
        !c->player_present&&(c->driver_class==2||c->driver_class==3);
}
static bool shift(void *context,uint32_t gear){
    TransmissionTrial *t=context;
    MwPhysicsTransmissionShiftState next=t->shift;
    bool accepted=mw_physics_transmission_commit_gear(&next,(int)gear,
        t->params->ratios,t->params->powertrain.mechanical.gear_count,
        t->params->powertrain.shift_speed);
    /* A refusal is normal source Shift behavior, not an execution failure.
       Multiple accepted requests require an ordered event queue, not collapse. */
    if(accepted){if(t->accepted)return false;t->shift=next;t->accepted=true;t->requested=gear;}
    return true;
}
static bool transmission(void *context,bool *reversing,uint32_t *gear){
    TransmissionTrial *t=context;*gear=t->shift.gear_slot;*reversing=*gear==0;return true;
}
static MwPhysicsTransmissionShiftState engine_shift(const MwVehicleRuntimeState *s){
    return (MwPhysicsTransmissionShiftState){s->engine.mechanical.gear_slot,
        s->engine.mechanical.clutch.mode,s->engine.mechanical.shift_delay};
}
static bool same_shift(MwPhysicsTransmissionShiftState a,MwPhysicsTransmissionShiftState b){
    return a.gear_slot==b.gear_slot&&a.clutch_state==b.clutch_state&&a.shift_delay==b.shift_delay;
}
bool mw_original_ai_physics_prepare(const MwOriginalRaceAIDriverState *driver,
    const MwOriginalRaceAISteeringInput *input,bool staging,
    const MwVehicleSourceContext *owner,const MwVehicleRuntimeParams *params,
    const MwVehicleRuntimeState *state,const MwVehicleRuntimeInput *raw,
    MwOriginalAIPhysicsPlan *out){
    if(!driver||!input||!params||!state||!raw||!out||!ai_owner(owner)||
       !input->transmission_present||raw->gear_requested||input->driver_class!=owner->driver_class||
       state->physical_key!=params->wheels.physical_key||
       !isfinite(raw->source_time)||raw->source_time<0||
       params->powertrain.mechanical.gear_count<1||params->powertrain.mechanical.gear_count>10||
       state->engine.mechanical.gear_slot>=params->powertrain.mechanical.gear_count)return false;
    MwOriginalAIPhysicsPlan plan={.next_driver=*driver,.input=*raw,
        .original_transmission=engine_shift(state),.physical_key=state->physical_key};
    TransmissionTrial trial={.params=params,.shift=plan.original_transmission};
    MwOriginalRaceAIDriverHooks hooks={shift,transmission,&trial};
    if(!mw_original_race_ai_driver_step(&plan.next_driver,input,staging,&hooks,&plan.trace))return false;
    const MwOriginalRaceAIControls *c=&plan.next_driver.controls;
    if(c->gas<0||c->gas>1||c->brake<0||c->brake>1||c->handbrake<0||c->handbrake>1||
       c->steering< -1||c->steering>1||c->steering_vertical!=0)return false;
    plan.input.throttle=c->gas;plan.input.brake=c->brake;
    plan.input.handbrake=c->handbrake;plan.input.steering=c->steering;
    plan.input.seconds=input->seconds;plan.input.gear_requested=false;
    plan.resulting_transmission=trial.shift;plan.gear_requested=trial.accepted;
    plan.requested_gear=trial.requested;plan.prepared=true;*out=plan;return true;
}
bool mw_original_ai_physics_bind(const MwOriginalAIPhysicsPlan *p,
    const MwVehicleSourceContext *owner,const MwVehicleRuntimeState *state,
    MwVehicleRuntimeProduced *out){
    if(!p||!p->prepared||!ai_owner(owner)||!state||!out||p->physical_key!=state->physical_key||
       !same_shift(p->original_transmission,engine_shift(state))||
       (out->present&MW_RUNTIME_REQUIRED_PRODUCERS)!=MW_RUNTIME_REQUIRED_PRODUCERS||
       !out->processed_controls_present||out->source_gear_requested||
       out->source_throttle!=p->input.throttle||out->source_brake!=p->input.brake||
       out->source_handbrake!=p->input.handbrake||out->source_steering!=p->input.steering)return false;
    MwVehicleRuntimeProduced next=*out;
    if(p->gear_requested){next.source_gear_requested=true;next.source_requested_gear=p->requested_gear;next.gear_request_authorized=true;}
    *out=next;return true;
}
