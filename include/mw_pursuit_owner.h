#ifndef MW_PURSUIT_OWNER_H
#define MW_PURSUIT_OWNER_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Original AIPursuit tail owner, not a substitute for admitted cops/visibility.
   Source scalar fields stay visible for actual constructor/profile producers. */
typedef struct {
    float time_since_seen,hidden_time,mode_timer,cooldown_required,
        cooldown_remaining,evade_level,pursuit_meter,spawn_timer,backup_timer;
    float last_known_position[3];
    uint32_t status;
    bool cooldown_displayed,force_heli_search,perp_in_sight,busted,bailed;
} MwPursuitOwner;
typedef struct {
    bool has_level,has_perp,hidden_from_cars,hidden_from_helicopters;
    bool is_player,has_player_hud;
    float hidden_multiplier,spawn_interval,inner_distance,middle_distance,
        outer_distance;
    float actual_nearest_3d,actual_bust_speed_mps,actual_target_speed_mps;
    float actual_target_position[3];
} MwPursuitOwnerTail;
typedef struct {bool cooldown_started,report_cooldown_infraction,notify_player_evaded;} MwPursuitOwnerCommands;
typedef struct {const unsigned char *data;size_t bytes;uint32_t levels,levels_at,free_count,free_at,race_count,race_at,escalation_key,crc;} MwPursuitOwnerPack;
typedef struct {
    uint32_t key;
    float hidden_multiplier,spawn_interval,inner_distance,middle_distance,
        outer_distance,cooldown_required,heat_divisor,engagement_range,
        backup_seconds,bust_speed_kmh,bonus_window;
    uint32_t rep_per_bucket;
    float source_heat_time[15],vision_near;
    uint32_t num_required_to_evade,backup_trigger_count;
} MwPursuitOwnerLevel;
typedef struct {
    uint32_t num_required_to_evade,fully_engaged_evaded,backup_trigger_count,
        fully_engaged,within_engagement_mask;
    float nearest_3d,nearest_2d;
} MwPursuitEngagement;
typedef struct {
    bool active,destroyed,has_pursuit_ai,support_vehicle;
    float actual_time_since_seen,actual_position[3];
} MwPursuitCopObservation;
/* AIPursuit 80035134..80035180. Request LockInPursuitAttribs on expiry. */
bool mw_pursuit_owner_backup(MwPursuitOwner *,float dt,bool *relock);
void mw_pursuit_owner_start(MwPursuitOwner *,MwPursuitEngagement *);
/* Original LockInPursuitAttribs2FDD4, after actual selected-level admission. */
bool mw_pursuit_owner_lock_level(MwPursuitOwner *,MwPursuitEngagement *,const MwPursuitOwnerLevel *);
/* Original roster/perception/engagement window34B18..34DB4. All original live
   roster entries (<=32 native bound) must be supplied, with actual sight clocks
   and positions. Output mask identifies real IPursuitAI.SetWithinEngagementRadius
   commands for the caller's corresponding actor; missing actors are not added. */
bool mw_pursuit_owner_observe_cops(MwPursuitOwner *,MwPursuitEngagement *,
    const MwPursuitCopObservation *,size_t actual_count,const float actual_target[3],
    bool has_level,float actual_engagement_range,float actual_backup_seconds,
    float actual_seconds);
/* Source-bound original pursuit profiles and escalation RefSpec arrays. */
bool mw_pursuit_owner_pack_open(MwPursuitOwnerPack *,const void *,size_t);
/* Mirrors actual SetHeat context: an active non-pursuit race selects the race
   array, otherwise the freeworld array. Level RefSpec index is trunc(heat)-1;
   returned original_heat_index is trunc(heat), used by cop rep arrays. */
bool mw_pursuit_owner_select(const MwPursuitOwnerPack *,uint32_t actual_escalation,
    float actual_heat,bool active_race,bool original_is_pursuit_race,
    MwPursuitOwnerLevel *,unsigned *original_heat_index);
/* Actual OnTask heat increment before real SetHeat ownership. The scale comes
   from the source profile indexed by actual career blacklist byte(0..14),
   with original upper clamp14; base/max come from actual race/bin owner. */
bool mw_pursuit_owner_heat(float actual_heat,float actual_seconds,
    float actual_heat_divisor,float actual_source_time_scale,
    float actual_base_heat,float actual_maximum_heat,float *);
typedef struct {
    bool has_perp,actual_target_visible,has_vehicle_ai,actual_target_has_pursuit;
    float actual_world_seconds,actual_last_traffic_hit_seconds,
        actual_911_time_remaining,actual_heat,actual_speed_mps;
} MwPursuitStartObservation;
/* Original CheckForPursuit255C0: real visibility plus an existing target
   pursuit,911 timer,traffic hit within1s,integer heat>3,or65mph speed threshold.
   Result admits target tracking; actual manager then joins/creates/attaches
   the player pursuit. It does not spawn a cop or award a milestone itself. */
bool mw_pursuit_check_start(const MwPursuitStartObservation *,bool *);
typedef struct {float refresh_timer,time_since_seen,cone_cosine;bool hidden_latch;} MwPursuitSight;
typedef struct {
    bool target_exists,target_active,has_perp,hidden_from_cars;
    bool attached_pursuit,has_level,pursuit_meter_can_show_busted;
    float source_vision_near,source_vision_far;
    float actual_cop_position[3],actual_cop_forward[3],actual_target_position[3];
} MwPursuitSightObservation;
/* Actual WCollisionMgr.CheckHitWorld service, mode3 and source raised endpoints.
   false means unavailable/failed, not a clear ray; caller must retain/pause the
   frame instead of turning a failed world query into an evasion observation. */
typedef bool (*MwPursuitWorldRay)(void *,const float from[4],const float to[4],unsigned mode,bool *actual_hit);
void mw_pursuit_sight_start(MwPursuitSight *);
/* Exact CanSeeTarget range/cone/hiding latch consumer and actual geometry query.
   Native numeric sqrt uses independently implemented source Gekko helpers. */
bool mw_pursuit_sight_can_see(MwPursuitSight *,const MwPursuitSightObservation *,MwPursuitWorldRay,void *,bool *);
/* Original visibility sample window80028114..800281D8:0.25s checks, one check
   per source update (no invented catchup); true observation resets seen age
   to-.25s. Base AI movement update remains its real owner's responsibility. */
bool mw_pursuit_sight_step(MwPursuitSight *,const MwPursuitSightObservation *,float actual_seconds,MwPursuitWorldRay,void *);
bool mw_pursuit_owner_can_show_busted(const MwPursuitOwner *,bool *);
/* Executes original OnTask3556C..35AA4 tail after actual source timer/perception
   producers. Caller must supply all original values; this function does not
   treat cop distance as line of sight or infer missing visibility state. */
bool mw_pursuit_owner_finish_task(MwPursuitOwner *,const MwPursuitOwnerTail *,float actual_seconds,MwPursuitOwnerCommands *);
/* Original simulation-task busted increment, before the separate timer task.
   actual_invulnerability is IRBVehicle.GetInvulnerability (special value1),
   and actual_world_moment is the real INIS.IsWorldMomement observation.
   nearest2d comes from source active cops with vertical separation<1.5. */
bool mw_pursuit_owner_bust_increment(bool actual_busted,bool actual_perp_in_sight,
    bool actual_bailed,bool has_rigid_body,uint32_t actual_invulnerability,
    bool actual_world_moment,float actual_seconds,float actual_target_speed_mps,
    float actual_bust_speed_mps,float actual_nearest_2d,float *);
/* Original strict timer>5 admission, after actual original timer update.
   Produces the source busted state/status3; actual manager/event consumers
   still own roster release, profile commit, impound and story effects. */
bool mw_pursuit_owner_admit_bust(MwPursuitOwner *,float actual_busted_timer,bool *newly_busted);
/* Original separate busted-timer task3434C..34374; increment is produced by the
   actual source simulation task, not a caller-supplied elapsed-time award. */
bool mw_pursuit_owner_busted_timer(float *actual_timer,float actual_increment);
/* Whole original ShouldEnd35B6C. actual_has_cops is the actual IPursuit.GetNumCops result; busted/bailed
   cleanup waits for that original roster to become empty. */
bool mw_pursuit_owner_should_end(bool actual_target_exists,float actual_evade,
    uint32_t actual_status,bool busted,bool bailed,bool actual_has_cops,bool *);
#endif
