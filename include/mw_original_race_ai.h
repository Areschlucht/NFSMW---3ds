#ifndef MW_ORIGINAL_RACE_AI_H
#define MW_ORIGINAL_RACE_AI_H
#include <stdbool.h>
#include <stdint.h>
#include "mw_ai_adaptive_pid.h"
/* Complete SuspensionRacer::DoAISteering80248A34. This branch is selected
 * when IHumanAI is absent or its actual IsPlayerSteering result is false. */
bool mw_original_race_ai_suspension_steering(uint32_t driver_style,float tire_steering,
    float raw_steering,float *maximum_degrees,float *turns);
/* Actual racer AIPerpVehicle::GetShortcutSkill80043110: owner fBaseSkill and
 * fGlueOutput, not the distinct fGlueSkill input or a race difficulty index. */
bool mw_original_race_ai_shortcut_skill(float base_skill,float glue_output,float *);
enum {MW_ORIGINAL_AI_GAS=0,MW_ORIGINAL_AI_BRAKE=1,MW_ORIGINAL_AI_HANDBRAKE=2,
    MW_ORIGINAL_AI_STEERING_VERTICAL=3,MW_ORIGINAL_AI_SHIFT=4,MW_ORIGINAL_AI_STEERING=5,MW_ORIGINAL_AI_MAX_COMMANDS=7};
typedef struct {
    uint32_t drive_flags,driver_class,current_gear;
    float desired_speed,current_speed;
    bool input_present,transmission_present,is_reversing,in_shock;
    bool reversing_speed,steering_behind;
} MwOriginalRaceAIGasBrakeInput;
typedef struct {uint32_t kind,gear;float value;} MwOriginalRaceAICommand;
typedef struct {uint32_t count;MwOriginalRaceAICommand commands[MW_ORIGINAL_AI_MAX_COMMANDS];} MwOriginalRaceAIGasBrakeOutput;
/* Complete numeric/control-command AIVehicle::OnGasBrake8001E4E4. Inputs are
 * actual owner/interface outputs, including desired speed from source race
 * planning. No native cruise speed, braking gain or guessed PID is inserted.
 * Returned commands preserve source order; caller stages/dispatches them to
 * real controls/transmission after simulation admission. Pure/atomic. */
bool mw_original_race_ai_gas_brake(const MwOriginalRaceAIGasBrakeInput *,MwOriginalRaceAIGasBrakeOutput *);
/* AISteer::GetDesiredSpeedToTarget8002C314: source target-relative catch-up
 * stage, not AIActionRace::GetPotentialSpeed or the desired-path producer. */
bool mw_original_race_ai_target_speed(float distance_error,float target_speed,float *);
enum {MW_ORIGINAL_AI_PID_SAMPLES=4};
typedef struct {float data[MW_ORIGINAL_AI_PID_SAMPLES],total,average;uint32_t count,index;} MwOriginalAIPidAverage;
typedef struct {
    MwOriginalAIPidAverage times,integral,derivative;
    float frequency,current_error,previous_error,throttle_brake,previous_desired_speed;
} MwOriginalRaceAIPidState;
typedef struct {MwOriginalRaceAIGasBrakeInput controls;float seconds;bool is_staging;} MwOriginalRaceAIPidInput;
/* Actual velocity-error constructor:4-sample windows,frequency30; throttle
 * accumulator and previous desired speed zero. Own arrays, no borrowed refs. */
bool mw_original_race_ai_pid_init(MwOriginalRaceAIPidState *);
/* Complete AIVehiclePid::OnGasBrake80025DA4 including actual PidError::Record
 * and Average::Record history. This is the override in AIVehicleRacecar's
 * source vtable. Desired path/speed and steering flags remain real producers. */
bool mw_original_race_ai_pid_gas_brake(MwOriginalRaceAIPidState *,
    const MwOriginalRaceAIPidInput *,MwOriginalRaceAIGasBrakeOutput *);
typedef struct {
    float curvature,skill,start_grip,end_grip,top_speed,ai_speed_multiplier;
    bool is_drag,future_road_blocked,pursuit_present,pursuit_is_jerk;
} MwOriginalRaceAISpeedInput;
/* Complete original GetPotentialSpeed80019284 NORMAL RACE branch
 * (AIActionRace::bIsPursuitMode=false). Skill tables and curvature speed-limit
 * arithmetic are source recovered. World navigation, actual action grip/top
 * speed and attrib0xEC57E16B speed multiplier must come from real producers.
 * The distinct pursuit-target strategy branch is not accepted by this API. */
bool mw_original_race_ai_potential_speed(const MwOriginalRaceAISpeedInput *,float *);
typedef struct {float data[5],total,average;uint32_t count,index;} MwOriginalAISteerAverage;
typedef struct {
    MwOriginalAISteerAverage times,integral,derivative;
    float frequency,current_error,previous_error;
} MwOriginalAISteerError;
typedef struct {
    MwOriginalAISteerError body,heading;
    MwAiAdaptivePID adaptive;
} MwOriginalRaceAISteeringState;
typedef struct {
    float position[3],destination[3],forward[3],linear_velocity[3];
    float desired_speed,speed_xz,current_speed,maximum_steering,seconds;
    uint32_t drive_flags,driver_class;
    int32_t source_tick;
    bool input_present,suspension_present,collision_body_present;
    bool transmission_present,is_reversing,reverse_override;
    /* Base reverse-override path's actual WRoadNav selected position and
       IInput.controls.handbrake. Missing nav for traffic class1 rejects. */
    bool road_nav_destination_present;
    float road_nav_destination[3],control_handbrake;
} MwOriginalRaceAISteeringInput;
typedef struct {
    MwOriginalRaceAIGasBrakeOutput controls;
    bool steering_behind_present,steering_behind,destination_present;
    float destination[3];
} MwOriginalRaceAISteeringOutput;
/* Actual source body/heading5sample errors and Complicated controller config.
 * human_drag_clamps is original (IVehicle.GetDriverStyle()==1 && GetDriverClass()==0). */
bool mw_original_race_ai_steering_init(MwOriginalRaceAISteeringState *,bool human_drag_clamps);
/* Full numeric PID steering, including source adaptive state and the base
 * reverse-override path. Position/forward/speed are actual interface values;
 * destination is the actual navigation/behavior owner field, not a guessed
 * lookahead. Ordered controls and any SetDest/behind state commit externally. */
bool mw_original_race_ai_steering_step(MwOriginalRaceAISteeringState *,
    const MwOriginalRaceAISteeringInput *,MwOriginalRaceAISteeringOutput *);
typedef struct {
    float position[3],destination[3],forward[3],current_speed;
    uint32_t drive_flags;
    bool reverse_override,transmission_present,is_reversing;
} MwOriginalRaceAIReverseInput;
/* Original OnReverse8001DEE0, first phase of OnDriving. The persistent bool
 * is original mReversingSpeed; it is not simply IsReversing. Uses full3D target
 * direction and actual body world-forward vector, preserving source shifts. */
bool mw_original_race_ai_reverse(bool *reversing_speed,
    const MwOriginalRaceAIReverseInput *,MwOriginalRaceAIGasBrakeOutput *);
typedef struct {float position[3],derivative[3],second_derivative[3],curvature_xz;} MwOriginalRaceAISplineSample;
/* Original USpline type0 Bezier evaluation/derivatives/curvature. Actual road
 * control points in source matrix order P0,C0,C1,P1 are required. Preserves
 * source matrix/FMA ordering, including original degenerate-curvature result.
 * Does not choose road connections, lanes or navigation lookahead distance. */
bool mw_original_race_ai_spline_sample(const float control_points[4][3],
    float parameter,MwOriginalRaceAISplineSample *);
/* Complete numeric WRoadNetwork::BuildSegmentSpline802FA380. Source packed
 * 22-byte WRoadSegment and actual two referenced node positions are required;
 * no inferred tangent or fitted curve. Produces source type0 control order. */
bool mw_original_race_ai_road_spline(const float node_positions[2][3],
    const unsigned char segment[22],float control_points[4][3]);
typedef struct {float last_update,position[3];} MwOriginalRaceAISeekState;
typedef struct {
    float source_clock,world_velocity[3];
    uint16_t current_segment_flags;
    bool perpetrator_is_racing,source_racer_filter_enabled,pursuit_present,pursuit_is_jerk;
} MwOriginalRaceAISeekInput;
typedef struct {uint32_t lane_type,path_type;bool race_filter,cop_filter;} MwOriginalRaceAISeekConfig;
typedef struct {
    /* These are actual world-navigation phases, all mandatory. A successful
     * empty callback or fitted destination is not an implementation. External
     * state participates in the caller's world simulation transaction. */
    bool (*update_roads)(void *);
    bool (*construct_clone_current)(void *,const MwOriginalRaceAISeekConfig *,bool *valid);
    bool (*set_path_type)(void *,uint32_t);
    bool (*set_nav_type)(void *,uint32_t);
    bool (*advance)(void *,float distance,const float direction[3],float seconds,float position[3]);
    void (*destroy_clone)(void *);
    void *context;
} MwOriginalRaceAISeekHooks;
/* Actual GetSeekAheadPosition800221AC scheduling/filters/lookahead. Cache
 * initialized by actual AIVehicle owner state, not invented flat-road points.
 * Road update runs even on cached calls. World clone/advance are explicit
 * required source providers; this does not substitute a native route walker. */
bool mw_original_race_ai_seek(MwOriginalRaceAISeekState *,const MwOriginalRaceAISeekInput *,
    const MwOriginalRaceAISeekHooks *,bool *refreshed);
typedef struct {float gas,brake,handbrake,steering,steering_vertical;} MwOriginalRaceAIControls;
typedef struct {
    MwOriginalRaceAISteeringState steering;
    MwOriginalRaceAIPidState gas_brake;
    MwOriginalRaceAIControls controls;
    bool reversing_speed,steering_behind;
} MwOriginalRaceAIDriverState;
typedef struct {
    /* Real transmission Shift may accept or refuse a request. bool is execution
     * success, not shift acceptance; query returns the actual resulting state.
     * Both callbacks stage mutations in the caller's admitted transaction. */
    bool (*shift)(void *,uint32_t requested_gear);
    bool (*transmission_state)(void *,bool *is_reversing,uint32_t *actual_gear);
    void *context;
} MwOriginalRaceAIDriverHooks;
typedef struct {
    MwOriginalRaceAIGasBrakeOutput reverse;
    MwOriginalRaceAISteeringOutput steering;
    MwOriginalRaceAIGasBrakeOutput gas_brake;
} MwOriginalRaceAIDriverOutput;
/* Seeds the actual owner/control values supplied by source construction/reset;
 * does not guess a current IInput state or reverse/behind flags. */
bool mw_original_race_ai_driver_init(MwOriginalRaceAIDriverState *,bool human_drag_clamps,
    const MwOriginalRaceAIControls *,bool reversing_speed,bool steering_behind);
/* Original OnDriving8001E8C4 order: reverse -> steering -> gas/brake. Actual
 * transmission feedback is observed between phases. Core state/output commit
 * atomically; caller aborts external trial transmission if a later phase fails.
 * Uses actual destination/grip/body inputs; does not insert native AI tuning. */
bool mw_original_race_ai_driver_step(MwOriginalRaceAIDriverState *,
    const MwOriginalRaceAISteeringInput *,bool is_staging,
    const MwOriginalRaceAIDriverHooks *,MwOriginalRaceAIDriverOutput *);
#endif
