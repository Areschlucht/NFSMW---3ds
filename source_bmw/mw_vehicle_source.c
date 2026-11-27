#include "mw_vehicle_source.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static float f32(float x){volatile float r=x;return r;}
static float clamp(float x,float a,float b){return x<a?a:x>b?b:x;}
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char *p){uint32_t n=word(p);float v;memcpy(&v,&n,4);return v;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
bool mw_vehicle_source_cog(const MwVehicleSourceCogInput *in,float out[3]){
    if(!in||!out||in->contact_count>4)return false;
    const float *v=&in->front_axle;for(unsigned i=0;i<8;i++)if(!isfinite(v[i]))return false;
    float rear=f32(in->front_axle-in->wheel_base);
    float fraction=f32(in->front_weight_bias*.009999999776482582f);
    if(!in->contact_count)fraction=.5f;
    float front_ride=f32(f32(in->front_ride_inches+in->ride_adjustment_inches)*.02539999969303608f);
    float rear_ride=f32(f32(in->rear_ride_inches+in->ride_adjustment_inches)*.02539999969303608f);
    out[0]=0;out[1]=f32(f32(in->roll_center_inches*.02539999969303608f)-f32(in->body_half_height+(front_ride>rear_ride?front_ride:rear_ride)));
    out[2]=fmaf(f32(in->front_axle-rear),fraction,rear);return true;
}
bool mw_vehicle_source_reverse_request(float speed,float gas,float brake,unsigned gear,unsigned *requested){
    if(!requested||!isfinite(speed)||!isfinite(gas)||!isfinite(brake))return false;
    if(gear!=0){if(speed<2.5f&&brake>0&&gas==0){*requested=0;return true;}}
    else if(speed>-5&&(brake==0||gas>0)){*requested=2;return true;}
    return false;
}
bool mw_vehicle_source_controls(float speed,float gas,float brake,float handbrake,unsigned gear,float *out_gas,float *out_brake){
    if(!out_gas||!out_brake||!isfinite(speed)||!isfinite(gas)||!isfinite(brake)||!isfinite(handbrake))return false;
    float g=gear==0?brake:gas,b=gear==0?gas:brake;
    if(gas<=0&&brake<=0){
        if(gear>0){if(speed<8)b=f32(1-f32(clamp(f32(speed/8),0,1)*.75f));}
        else b=f32(1-f32(clamp(f32(-speed/10),0,1)*.75f));
    }
    if(handbrake!=0)b=0;
    *out_gas=g;*out_brake=b;return true;
}
float mw_vehicle_source_speedometer(const MwPhysicsTireDimensions *tires,float gear,float final,float idle,float redline,float rpm){
    if(!tires||!isfinite(gear)||!isfinite(final)||!isfinite(idle)||!isfinite(redline)||!isfinite(rpm))return NAN;
    float ratio=fabsf(f32(gear*final)),range=f32(redline-idle);if(ratio<=0||range<=0)return 0;
    float rear=f32(mw_physics_tire_diameter_m(tires,0)*.5f);
    float radius=f32(fmaf(mw_physics_tire_diameter_m(tires,1),.5f,rear)*.5f);
    float r=f32(f32(rpm-idle)/ratio);r=f32(r/range);r=f32(r*redline);r=f32(r*.10471976548433304f);return f32(r*radius);
}
float mw_vehicle_source_max_speed(const MwVehicleRuntimeParams *p){
    if(!p||p->powertrain.speed_limiter_count||!p->powertrain.mechanical.gear_count)return NAN;
    const MwPhysicsTransmissionEngineParams *e=&p->powertrain.mechanical;
    return mw_vehicle_source_speedometer(&p->wheels.dimensions,e->ratios[e->gear_count-1],e->final_gear,e->torque.idle_rpm,e->torque.red_line_rpm,e->torque.red_line_rpm);
}
bool mw_vehicle_source_params_open(MwVehicleSourceParams *out,const void *data,size_t size){
    if(!out||!data||size!=112)return false;
    const unsigned char *p=data;
    if(memcmp(p,"NVP1",4)||word(p+4)!=1||word(p+8)!=size||word(p+12)!=crc(p+16,size-16))return false;
    if(!word(p+16)||!word(p+20))return false;
    static const unsigned char attributes[32]={0x5b,0x69,0xc4,0x4f,0xfc,0xfc,0x70,0x13,0xa3,0xf2,0x49,0x00,0xb3,0x36,0x17,0x00,0x2b,0x1f,0x68,0xf2,0x48,0x4a,0x91,0x08,0xda,0xa5,0xbf,0xe5,0xd7,0x2a,0xd2,0x0c};
    if(memcmp(p+32,attributes,32))return false;
    static const unsigned char dol[32]={0x33,0xc5,0xea,0xe6,0x99,0xf8,0x71,0xbe,0xac,0x05,0x9b,0x69,0x32,0x47,0x5c,0xad,0x5e,0x9f,0x61,0x0b,0xb2,0xb2,0x29,0x8e,0x04,0x6d,0x04,0x37,0x57,0xb9,0x41,0x66};
    if(memcmp(p+64,dol,32))return false;
    for(unsigned i=24;i<32;i++)if(p[i])return false;
    for(unsigned i=104;i<112;i++)if(p[i])return false;
    MwVehicleSourceParams q={word(p+16),word(p+20),real(p+96),real(p+100)};
    if(!isfinite(q.front_weight_bias)||!isfinite(q.roll_center_inches))return false;
    *out=q;return true;
}
bool mw_vehicle_source_context_init(MwVehicleSourceContext *out,const MwVehicleSourceParams *p){
    if(!out||!p||!p->physical_key||!p->chassis_key||!isfinite(p->front_weight_bias)||!isfinite(p->roll_center_inches))return false;
    /* QuickGame::CreatePlayers802815EC binds first player's SetSettings(0).
       PlayerSettings::Default8015F808 supplies transmission0/handling1.
       LocalPlayer's earlier constructor-only state has no bound settings. */
    MwVehicleSourceContext c={0};c.chassis=*p;c.player_present=true;c.settings_present=true;c.handling_enabled=true;
    c.input_player_behavior_present=true;c.suspension_human_ai_present=true;c.human_ai_is_player_steering=true;
    /* PVehicle constructor80211E7C..80211F24: zero local velocity, slip angle,
       signed/absolute speed and PHYSICS_MODE_SIMULATED(1). These cache values
       are real source constructor outputs, not a refresh-timing assumption. */
    c.physics_mode=MW_VEHICLE_PHYSICS_SIMULATED;c.signed_speed_cache_present=true;
    *out=c;return true;
}
bool mw_vehicle_source_owner_tick(MwVehicleSourceContext *out,
    const MwOriginalRigidBody *body,bool collision_body_present){
    if(!out||out->physics_mode>MW_VEHICLE_PHYSICS_SIMULATED)return false;
    if(out->physics_mode==MW_VEHICLE_PHYSICS_INACTIVE)
        return out->signed_speed_cache_present&&isfinite(out->signed_speed_cache)&&
            isfinite(out->absolute_speed_cache);
    MwVehicleSourceContext c=*out;
    if(!body||!collision_body_present){
        memset(c.owner_local_velocity,0,sizeof(c.owner_local_velocity));
        c.owner_slip_angle=c.signed_speed_cache=c.absolute_speed_cache=0;
    }else{
        const float *m=body->orientation,*v=body->velocity;
        for(unsigned i=0;i<16;i++)if(!isfinite(m[i]))return false;
        for(unsigned i=0;i<3;i++)if(!isfinite(v[i]))return false;
        /* Original ConvertWorldToLocal transposes the actual body orientation
           before VU0_MATRIX3x4_vect3mult (nested y/z fused operations). */
        for(unsigned i=0;i<3;i++)c.owner_local_velocity[i]=fmaf(m[i*4+2],v[2],
            fmaf(m[i*4+1],v[1],f32(m[i*4]*v[0])));
        float local_z=c.owner_local_velocity[2];if(local_z<0)local_z=-local_z;
        c.owner_slip_angle=mw_physics_contact_angle_turns(c.owner_local_velocity[0],local_z);
        float squared=fmaf(v[2],v[2],f32(f32(v[0]*v[0])+f32(v[1]*v[1])));
        float speed=mw_gekko_sqrt_newton1(squared);
        /* ICollisionBody.GetForwardVector delegates to actual Primitive
           orientation+90, i.e. the original body matrix's row8..10. */
        float direction=fmaf(m[10],v[2],f32(f32(m[8]*v[0])+f32(m[9]*v[1])));
        if(direction<0)speed=-speed;
        c.signed_speed_cache=speed;c.absolute_speed_cache=speed<0?-speed:speed;
        if(!isfinite(c.owner_slip_angle)||!isfinite(c.signed_speed_cache)||
           !isfinite(c.absolute_speed_cache))return false;
        for(unsigned i=0;i<3;i++)if(!isfinite(c.owner_local_velocity[i]))return false;
    }
    c.signed_speed_cache_present=true;*out=c;return true;
}
bool mw_vehicle_source_produce(void *context,const MwVehicleRuntimeParams *p,const MwVehicleRuntimeState *s,const MwVehicleRuntimeInput *raw,MwVehicleRuntimeProduced *out){
    if(!context||!p||!s||!raw||!out)return false;
    const MwVehicleSourceContext *c=context;
    if(c->chassis.physical_key!=p->wheels.physical_key||c->chassis.chassis_key!=p->wheels.chassis_key||c->driver_class>6||c->driver_style>1||c->steering_device>2)return false;
    if(!c->signed_speed_cache_present||!isfinite(c->signed_speed_cache)||
       !isfinite(c->absolute_speed_cache))return false;
    /* ComputeState replaces suspension controls for these owner branches,
       separately from preceding engine input. Keep that unimplemented bridge
       explicit instead of applying normal driving controls to a stopped car. */
    if(c->force_stop||c->destroyed)return false;
    for(unsigned i=0;i<7;i++)if(!isfinite(c->tunings[i]))return false;
    if(!isfinite(c->perfect_launch)||!isfinite(c->boost_interface_scalar)||!isfinite(c->drag_shift_boost))return false;
    MwVehicleRuntimeProduced v={0};
    v.steering_owner_present=true;v.suspension_human_ai_present=c->suspension_human_ai_present;
    v.human_ai_is_player_steering=c->human_ai_is_player_steering;
    MwVehicleSourceCogInput cg={p->wheels.front_axle,p->wheels.wheel_base,c->chassis.front_weight_bias,c->chassis.roll_center_inches,p->wheels.axles[0].ride_height_inches,p->wheels.axles[1].ride_height_inches,c->tunings_present?c->tunings[3]:0,p->body.halfextent[1],s->previous_contact_count};
    if(!mw_vehicle_source_cog(&cg,v.local_cg))return false;
    v.local_cg_present=true;
    /* IVehicle::GetSpeed8022E1E0 loads cached PVehicle.mSpeed+124.
       UpdateLocalVelocities80214358 derives signed 3D magnitude, not the
       longitudinal component; its scheduling/cache producer remains explicit. */
    float forward=c->signed_speed_cache;
    float gas=clamp(raw->throttle,0,1),brake=clamp(raw->brake,0,1);
    unsigned resulting_gear=s->engine.mechanical.gear_slot,requested;
    if(c->input_player_behavior_present){
    /* FetchInput8041F020 snap deadzone, applied before reverse/auto brake. */
    if(gas>=f32(1-.05000000074505806f))gas=1;else if(gas<=.05000000074505806f)gas=0;
    if(brake>=f32(1-.05000000074505806f))brake=1;else if(brake<=.05000000074505806f)brake=0;
    if(mw_vehicle_source_reverse_request(forward,gas,brake,resulting_gear,&requested)){
        /* ITransmission::Shift80269ED8 ->EngineRacer8025617C ->source commit.
           The source request wrapper performs bounds/commit then sets these
           two flags; no additional manual/automatic gate is imposed. */
        MwPhysicsTransmissionShiftState shift={resulting_gear,s->engine.mechanical.clutch.mode,s->engine.mechanical.shift_delay};
        if(mw_physics_transmission_commit_gear(&shift,(int)requested,p->ratios,p->powertrain.mechanical.gear_count,p->powertrain.shift_speed)){
            resulting_gear=shift.gear_slot;v.source_gear_requested=true;v.source_requested_gear=requested;v.gear_request_authorized=true;
        }
    }
    v.source_handbrake=clamp(raw->handbrake,0,1);v.source_steering=clamp(raw->steering,-1,1);
    if(!mw_vehicle_source_controls(forward,gas,brake,v.source_handbrake,resulting_gear,&v.source_throttle,&v.source_brake))return false;
    }else{
        if(!c->ai_controls_present)return false;
        /* IInput values already produced by actual AI OnDriving. The human
           pad deadzone, reverse request and coast braking do not run here. */
        v.source_throttle=raw->throttle;v.source_brake=raw->brake;
        v.source_handbrake=raw->handbrake;v.source_steering=raw->steering;
    }
    v.processed_controls_present=true;
    bool gamebreaker=c->player_present&&c->gamebreaker;
    v.engine.input_present=1;v.engine.automatic_enabled=c->human_ai_automatic||(!(c->player_present&&c->settings_present&&c->manual_transmission)&&c->driver_style!=1);v.engine.rev_block=c->rev_block;
    v.engine.external.vehicle_mode_b8=c->driver_class;v.engine.external.vehicle_gate_48=c->staging;v.engine.external.vehicle_scalar_58=c->perfect_launch;v.engine.external.vehicle_speed_128=c->absolute_speed_cache;
    v.engine.external.boost_interface_present=c->boost_interface_present;v.engine.external.boost_interface_scalar=c->boost_interface_scalar;
    v.engine.nos.recharge_inhibited=c->recharge_inhibited;v.engine.nos.unlimited_global=c->unlimited_nos;v.engine.nos.tuning_present=c->tunings_present;v.engine.nos.tuning_14=c->tunings[5];
    v.steering.interface_mode=c->steering_device;v.steering.effect_present=c->tunings_present;v.steering.effect_0=c->tunings[0];v.steering.blend_100=gamebreaker?1:0;
    v.assists.engine_interface_present=true;v.assists.engine_max_speed=mw_vehicle_source_max_speed(p);if(!isfinite(v.assists.engine_max_speed))return false;
    MwPlayerRouteInput *r=&v.assists.routing;r->blend_100=gamebreaker?1:0;r->disable_110=s->assists.yaw.ramp;r->wheel_disable_mask=c->blown_tire_mask;r->flags_c4=(c->staging?1:0)|(c->destroyed?2:0);r->mode_c8=c->driver_style;
    r->effect_present=c->tunings_present;r->effect_4=c->tunings[1];r->effect_8=c->tunings[2];r->controller_present=c->player_present;r->settings_present=c->settings_present;r->controller_byte_2a=c->handling_enabled;
    /* ComputeState80245460: optional IDragTransmission getter, else1. */
    r->grip_d4=c->drag_transmission_present?c->drag_shift_boost:1;
    v.wheels.additional_ride_height_inches=cg.ride_adjustment_inches;v.wheels.scales.vehicle_mode_c8=(int)c->driver_style;v.wheels.scales.effect_100=gamebreaker?1:0;v.wheels.scales.additional_grip_argument=c->perfect_launch;v.wheels.scales.include_additional_grip=!c->staging;
    v.wheels.distribution.assist_flags=s->assists.traction.stage;v.wheels.distribution.assist_strength=s->assists.traction.scale;
    v.mechanical.drag_scale=f32(1-f32((gamebreaker?1.f:0)*.75f));v.mechanical.downforce_scale=c->driver_style==1?1.5f:1;v.mechanical.effect_present=c->tunings_present;v.mechanical.effect_value=c->tunings[4];
    v.induction_tuning_present=c->tunings_present;v.induction_tuning_18=c->tunings[6];v.body_before_engine=true;v.engine_before_suspension=true;v.present=MW_RUNTIME_REQUIRED_PRODUCERS;*out=v;return true;
}
