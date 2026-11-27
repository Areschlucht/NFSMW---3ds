#ifndef MW_PURSUIT_PROGRESS_H
#define MW_PURSUIT_PROGRESS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum {MW_PURSUIT_TYPES=32,MW_PURSUIT_MILESTONES=128,MW_PURSUIT_SPEEDTRAPS=128,
      MW_PURSUIT_DESTROYED=256,MW_PURSUIT_PROGRESS_SAVE_BYTES=8192};
typedef struct {const unsigned char *data;size_t bytes;uint32_t types,milestones,traps,type_at,milestone_at,trap_at,crc,cops,levels,cop_at,level_at;} MwPursuitProgressPack;
typedef struct {uint32_t key,flags;float current,best;} MwPursuitTypeProgress;
typedef struct {
    uint32_t type_key,challenge_key;
    uint8_t state,flags;uint16_t bin;
    float required,recorded;
} MwPursuitMilestone;
typedef struct {uint16_t flags,bin;uint32_t key,trigger;float required_mps,recorded_mps;} MwPursuitSpeedTrap;
typedef struct {
    uint32_t key,bin,bounty;float required_kmh,position[3],radius;
} MwPursuitSpeedTrapDefinition;
typedef struct {
    uint32_t at_stake[4],completed[4],speedtraps[4],bounty_awarded;
    bool profile_changed,progress_changed,pursuit_ended,escaped;
} MwPursuitProgressChange;
typedef struct {
    uint32_t alias_id,car_key,pack_crc,total_bounty;
    uint64_t serial,active_run,last_event;
    uint32_t type_count,milestone_count,trap_count;
    bool active;
    float duration,cop_bonus_timer;
    uint32_t cop_bonus_multiplier,cops_destroyed,destroyed_count,damaged_count;
    int32_t pending_normal,pending_cop;
    uint16_t evaded_count,busted_count;
    uint64_t destroyed[MW_PURSUIT_DESTROYED];
    uint64_t damaged[MW_PURSUIT_DESTROYED];
    MwPursuitTypeProgress types[MW_PURSUIT_TYPES];
    MwPursuitMilestone milestones[MW_PURSUIT_MILESTONES];
    MwPursuitSpeedTrap traps[MW_PURSUIT_SPEEDTRAPS];
} MwPursuitProgress;
typedef struct {
    int32_t cops_destroyed,heli_spawns,roadblocks_deployed,cops_damaged,
        traffic_hit,spikes_deployed,heli_spikes_deployed,cop_cars_deployed,
        support_deployed,property_damage_value;
} MwPursuitCostCounters;
typedef struct {float bonus_timer;uint32_t multiplier,destroyed;int32_t pending;} MwPursuitCopScore;
typedef struct {float duration,bonus_timer;int32_t pending;} MwPursuitClockScore;
typedef struct {uint32_t bounty;uint16_t evaded,busted;} MwPursuitProfileScore;
/* Pure source consumers, usable by the original owner as well as native state. */
bool mw_pursuit_milestone_goal(const MwPursuitMilestone *,float actual_value,bool *);
bool mw_pursuit_milestone_progress(MwPursuitMilestone *,float actual_value,bool *at_stake);
bool mw_pursuit_milestone_end(MwPursuitMilestone *,bool escaped,float actual_current,bool *completed);
bool mw_pursuit_type_track(MwPursuitTypeProgress *,float actual_value,bool *new_best);
bool mw_pursuit_speedtrap_notify(MwPursuitSpeedTrap *,float actual_speed_mps,bool *triggered);
int32_t mw_pursuit_cost_to_state(const MwPursuitCostCounters *);
bool mw_pursuit_cop_score(MwPursuitCopScore *,int32_t actual_rep_points,float actual_bonus_window,bool actual_stats_admitted,bool credit_allowed);
bool mw_pursuit_clock_score(MwPursuitClockScore *,float actual_seconds,uint32_t source_status,int32_t actual_bucket_rep,bool actual_stats_admitted,bool credit_allowed);
bool mw_pursuit_profile_commit(MwPursuitProfileScore *,uint32_t actual_pending,bool escaped);
/* Immutable source-bound NPM1. No runtime allocation or executable emulation. */
bool mw_pursuit_progress_pack_open(MwPursuitProgressPack *,const void *,size_t);
bool mw_pursuit_progress_speedtrap(const MwPursuitProgressPack *,unsigned,MwPursuitSpeedTrapDefinition *);
/* Actual alias/current owned-car record and observed aggregate bounty are
   mandatory. New native sidecar; never overwrites original game save formats. */
bool mw_pursuit_progress_start(MwPursuitProgress *,const MwPursuitProgressPack *,uint32_t alias_id,uint32_t owned_car,uint32_t actual_total_bounty);
/* Actual owned-car record rebind, outside a live pursuit only. Counters come
   from the persistent native owned-car record; aggregate bounty/goals remain
   Alias-owned and are never reset by switching cars. */
bool mw_pursuit_progress_bind_car(MwPursuitProgress *,uint32_t owned_car,
    uint16_t actual_evaded,uint16_t actual_busted);
bool mw_pursuit_progress_enable_bin(MwPursuitProgress *,unsigned bin);
bool mw_pursuit_progress_begin(MwPursuitProgress *,uint64_t *run);
/* Original source task duration/bonus-timer decrement and ten-second-boundary rep
   award, from the ACTUAL selected pursuitlevels collection. No catch-up prize
   multiplication or guessed heat table. actual_stats_admitted is original
   mAllowStatsToAccumulate (freeworld OR GetIsPursuitRace field2B1F54F6),
   distinct from pending bounty admission (freeworld OR actual race type8). Does not synthesize evasion/damage. */
bool mw_pursuit_progress_tick(MwPursuitProgress *,const MwPursuitProgressPack *,
    uint64_t run,uint64_t sequence,float actual_seconds,uint32_t source_level,
    uint32_t source_pursuit_status,bool actual_stats_admitted,bool free_world,int32_t original_race_type,
    MwPursuitProgressChange *);
/* Real admitted destroyed cop incarnation only. Uses original aivehicle rep
   array at actual source heat index and selected pursuitlevel bonus timer.
   Stable incarnation identities reject duplicate destruction; no proximity,
   impact-without-destruction or arbitrary amount earns cop bounty. */
bool mw_pursuit_progress_cop_destroyed(MwPursuitProgress *,const MwPursuitProgressPack *,
    uint64_t run,uint64_t sequence,uint64_t destroyed_incarnation,
    uint32_t source_cop_profile,unsigned source_heat_index,uint32_t source_level,
    bool actual_stats_admitted,bool free_world,int32_t original_race_type,MwPursuitProgressChange *);
/* Original player-caused cop-damage notification, after the actual damage
   owner admits it. Incarnation latch mirrors the caller's damaged-by-perp
   guard; repeated contact/proximity cannot count as another damaged cop. */
bool mw_pursuit_progress_cop_damaged(MwPursuitProgress *,uint64_t run,
    uint64_t sequence,uint64_t damaged_incarnation,bool actual_stats_admitted,bool free_world,MwPursuitProgressChange *);
/* Original GManager.UpdatePursuit observation order: actual current pursuit
   cost, actual lifetime perpetrator cost, then normal+cop pending bounty.
   Cost counters and lifetime cost must come from the actual admitted pursuit /
   perpetrator owners; no synthetic property/deployment events are generated.
   Pending bounty is read from this producer, never supplied as an award. */
bool mw_pursuit_progress_observe(MwPursuitProgress *,uint64_t run,uint64_t sequence,
    const MwPursuitCostCounters *actual_cost,int32_t actual_lifetime_cost,
    bool free_world,MwPursuitProgressChange *);
/* Actual original TrackValue notification only. Sequence is a monotonic native
   message identity, not a scoring input. Free-world matches original no-race
   milestone-notification gate; value/current/best still update during a race.
   Pursuit-local type notifications require the live admitted run. */
bool mw_pursuit_progress_track(MwPursuitProgress *,uint64_t run,uint64_t sequence,
    uint32_t type_key,float actual_value,bool free_world,MwPursuitProgressChange *);
/* Actual player-pursuit evasion/bust only. Evasion first tracks the original
   pursuit_evasion_time using actual IPursuit::GetPursuitDuration, then source
   pursuit-over completion/awards. Failed/busted pursuits restore at-stake goals
   to active and grant no milestone bounty. Run/sequence prevent duplicate end. */
bool mw_pursuit_progress_end(MwPursuitProgress *,const MwPursuitProgressPack *,uint64_t run,
    uint64_t sequence,bool escaped,float actual_duration,bool free_world,MwPursuitProgressChange *);
/* Activate only after the original trigger/UI owner admits this source trap.
   Entry supplies the actual controlled-player speed in km/h. No proximity or
   default speed invents a pass. The source NotifyTriggered clears active and
   sets completion; repeated unactivated notifications award nothing. */
bool mw_pursuit_progress_activate_speedtrap(MwPursuitProgress *,uint32_t key);
bool mw_pursuit_progress_trigger_speedtrap(MwPursuitProgress *,const MwPursuitProgressPack *,
    uint64_t sequence,uint32_t key,float actual_speed_kmh,bool player_entry,bool free_world,MwPursuitProgressChange *);
/* Original RefreshProgress count: state4 normal milestones +completed speedtrap
   flag4 for the requested bin. No estimated count or minimum is inserted. */
bool mw_pursuit_progress_summary(const MwPursuitProgress *,unsigned bin,uint32_t *completed,uint32_t *total_bounty);
bool mw_pursuit_progress_save(const MwPursuitProgress *,void *,size_t);
bool mw_pursuit_progress_load(MwPursuitProgress *,const MwPursuitProgressPack *,
    uint32_t alias_id,const void *,size_t);
#endif
