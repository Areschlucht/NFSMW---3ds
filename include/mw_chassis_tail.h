#ifndef MW_CHASSIS_TAIL_H
#define MW_CHASSIS_TAIL_H
#include <stdbool.h>
#include <stdint.h>
#include "mw_original_rigid_body.h"
/* Original Physics-task tail after DoWheelForces. This is distinct from the
 * rigid body's SimStart/OnEndFrame ShouldSleep phase. Matrix is source Y-up
 * bMatrix4 layout; local vectors are the original ComputeState snapshot. */
typedef struct {
    float body_matrix[16];
    float local_linear_velocity[3],local_angular_velocity[3],angular_velocity_world[3];
    float force_world[3],torque_world[3];
    float speed,throttle,brake,handbrake;
    uint32_t common_flags,contact_count,wheel_count;
    bool has_had_collision;
} MwChassisSleepInput;
typedef struct {
    uint32_t source_result;
    bool damp_present,wrench_present,linear_present,angular_present;
    float damp_argument;
    uint32_t zero_wheel_mask;
    float force[3],torque[3],linear_velocity[3],angular_velocity[3];
} MwChassisSleepOutput;
/* Original Chassis::DoSleep802446F0..80244AFC. Returned ordered commands:
 * result1: Damp(argument), then SetWheelAngularVelocity(i,+0) in index order.
 * result2: Resolve(force,torque), SetLinearVelocity, SetAngularVelocity.
 * Capture actual body accumulators/HasHadCollision after this tick's wheel
 * forces; do not feed invented zero accumulators or reconstruct common locals
 * from a body changed by later commands. No state mutation on failure. */
bool mw_chassis_sleep_commands(const MwChassisSleepInput *,MwChassisSleepOutput *);
/* Numeric RigidBody::Damp80239698: scale velocity, angular velocity, force and
 * torque by (1-argument), without changing pose/status/flags or waking. */
bool mw_chassis_body_damp(MwOriginalRigidBody *,float argument);
/* Applies the ordered DoSleep commands to a trial body and four wheel angular
 * speeds. The ComputeState input is the original pre-wheel snapshot; the body
 * supplies current accumulators after wheel forces/jump stabilization. Caller
 * supplies actual HasHadCollision/contact count. Atomic on failure. This does
 * NOT implement DoAerobatics/DoJumpStabilizer or the entire task tail. */
bool mw_chassis_sleep_apply(const MwChassisSleepInput *,MwOriginalRigidBody *,
    float wheel_angular_speed[4],bool *wake_event,MwChassisSleepOutput *);
/* Original Chassis::DoTireHeat80244330..80244450. Actual source staging flag1
 * checks wheels in index order, heating once when first slip exceeds threshold;
 * outside staging the original heat cools toward its source minimum. */
bool mw_chassis_tire_heat(float current_heat,uint32_t common_flags,
    const float *source_longitudinal_slip,uint32_t wheel_count,float seconds,float *next_heat);
typedef struct {float jump_time,jump_altitude;} MwChassisJumpState;
typedef struct {
    float body_matrix[16],linear_velocity[3],local_angular_velocity[3],inertia[3];
    float ground_plane[4],mass,speed,seconds;
    uint32_t contact_count;
    bool collision_body_present,is_in_ground_contact;
} MwChassisJumpInput;
typedef struct {bool wrench_present;float force[3],torque[3];} MwChassisJumpOutput;
/* Original DoJumpStabilizer80245960, with actual ICollisionBody ground plane,
 * wheel contact count and IsInGroundContact producer outputs. Persistent jump
 * time/altitude are chassis+88/+8C, distinct from each wheel's air timer. */
bool mw_chassis_jump_step(MwChassisJumpState *,const MwChassisJumpInput *,MwChassisJumpOutput *);
typedef struct {MwChassisJumpState jump;float tire_heat;} MwChassisTailState;
typedef struct {MwChassisJumpOutput jump;MwChassisSleepOutput sleep;bool wake_event;} MwChassisTailOutput;
/* Remaining numerical task tail AFTER caller updates Wheel timers, clears
 * chassis+1B0/+1B4 and passes the original no-op Tire::EndFrame calls. Performs
 * heat -> jump stabilizer -> Resolve -> sleep, preserving actual snapshots and
 * staging state/body/wheel changes atomically. Events remain caller-owned. */
bool mw_chassis_tail_apply(MwChassisTailState *,const MwChassisJumpInput *,
    const MwChassisSleepInput *,const float longitudinal_slip[4],
    MwOriginalRigidBody *,float wheel_angular_speed[4],MwChassisTailOutput *);
#endif
