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
/* Executes original OnTask3556C..35AA4 tail after actual source timer/perception
   producers. Caller must supply all original values; this function does not
   treat cop distance as line of sight or infer missing visibility state. */
bool mw_pursuit_owner_finish_task(MwPursuitOwner *,const MwPursuitOwnerTail *,float actual_seconds,MwPursuitOwnerCommands *);
/* Original separate busted-timer task3434C..34374; increment is produced by the
   actual source simulation task, not a caller-supplied elapsed-time award. */
bool mw_pursuit_owner_busted_timer(float *actual_timer,float actual_increment);
/* Whole original ShouldEnd35B6C. owner_terminal_ready is the actual IPursuit
   virtual owner predicate; it is not guessed from proximity/elapsed time. */
bool mw_pursuit_owner_should_end(bool actual_target_exists,float actual_evade,
    uint32_t actual_status,bool busted,bool bailed,bool owner_terminal_ready,bool *);
#endif
