#ifndef MW_VEHICLE_SOURCE_H
#define MW_VEHICLE_SOURCE_H
#include "mw_vehicle_runtime.h"
/* Remaining actual chassis layout values used by Chassis::SetCOG. */
typedef struct {uint32_t physical_key,chassis_key;float front_weight_bias,roll_center_inches;} MwVehicleSourceParams;
enum { MW_VEHICLE_PHYSICS_INACTIVE=0,MW_VEHICLE_PHYSICS_SIMULATED=1,
       MW_VEHICLE_PHYSICS_EMULATED=2 };
/* Source InputPlayer/owner/settings state. These are gameplay outputs, not
   handling calibration. The caller changes them when the owner changes. */
typedef struct {
    MwVehicleSourceParams chassis;
    uint32_t driver_class,driver_style,steering_device;
    bool player_present,settings_present,manual_transmission,handling_enabled;
    /* Actual admitted behavior/interface ownership, not driver-class inference.
       Without InputPlayer, controls must be the completed source AI output. */
    bool input_player_behavior_present,ai_controls_present;
    bool suspension_human_ai_present,human_ai_is_player_steering;
    bool staging,destroyed,animating,force_stop,gamebreaker,recharge_inhibited,rev_block;
    bool human_ai_automatic,boost_interface_present,unlimited_nos,drag_transmission_present;
    float perfect_launch,boost_interface_scalar,drag_shift_boost;
    uint32_t blown_tire_mask;
    bool tunings_present;
    float tunings[7];
    /* Actual PVehicle.mSpeed+124 and mAbsSpeed+128, read by GetSpeed8022E1E0
       and GetAbsoluteSpeed8022E1D0 respectively. Its owner task updates both
       on source scheduling boundaries. Neither is current local Z velocity.
       Construction admits the original zero pair; the original owner phase
       refreshes it before behavior/input/engine consumers. */
    bool signed_speed_cache_present;
    float signed_speed_cache,absolute_speed_cache;
    /* Actual PVehicle constructor/owner-task cache, distinct from suspension
       ComputeState: local velocity+13C, slip angle+134, physics mode+160. */
    float owner_local_velocity[3],owner_slip_angle;
    uint32_t physics_mode;
} MwVehicleSourceContext;
typedef struct {
    float front_axle,wheel_base,front_weight_bias,roll_center_inches;
    float front_ride_inches,rear_ride_inches,ride_adjustment_inches,body_half_height;
    uint32_t contact_count;
} MwVehicleSourceCogInput;
/* Original SetCOG80244E18, including airborne 50% weight distribution. */
bool mw_vehicle_source_cog(const MwVehicleSourceCogInput *,float out[3]);
/* InputPlayer DoAutoReverse request and DoAutoBraking. Gear application occurs
   between these operations in the original caller; pass its resulting gear. */
bool mw_vehicle_source_reverse_request(float speed,float gas,float brake,unsigned gear,unsigned *requested);
bool mw_vehicle_source_controls(float speed,float gas,float brake,float handbrake,unsigned resulting_gear,float *out_gas,float *out_brake);
float mw_vehicle_source_max_speed(const MwVehicleRuntimeParams *);
/* Source Physics::Info::Speedometer with an empty SPEED_LIMITER array. */
float mw_vehicle_source_speedometer(const MwPhysicsTireDimensions *,float ratio,float final_gear,float idle,float redline,float rpm);
bool mw_vehicle_source_params_open(MwVehicleSourceParams *,const void *,size_t);
/* Normal local human/GamePad/settings construction, including original
   PVehicle cache zeros and PHYSICS_MODE_SIMULATED. Caller supplies the
   source-bound chassis sidecar; this function does not invent attributes. */
bool mw_vehicle_source_context_init(MwVehicleSourceContext *,const MwVehicleSourceParams *);
/* Source owner callback BEFORE the behavior traversal/InputPlayer: source
   PhysicsObject.OnTask802177D0 invokes PVehicle.OnTaskSimulate80214778 first.
   Simulated full-body mode runs original UpdateLocalVelocities80214358.
   Inactive mode retains the prior actual cache; emulated mode requires its
   different body/getter implementation and is explicitly rejected here.
   A missing body/collision interface follows original zero-cache branch.
   Atomic on failure. No direct pose/velocity mutation or tuning. */
bool mw_vehicle_source_owner_tick(MwVehicleSourceContext *,
    const MwOriginalRigidBody *,bool collision_body_present);
bool mw_vehicle_source_produce(void *,const MwVehicleRuntimeParams *,const MwVehicleRuntimeState *,const MwVehicleRuntimeInput *,MwVehicleRuntimeProduced *);
#endif
