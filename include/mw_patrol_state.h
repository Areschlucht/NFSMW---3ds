#ifndef MW_PATROL_STATE_H
#define MW_PATROL_STATE_H

#include "mw_pursuit_owner.h"

typedef enum {
    MW_PATROL_IDLE,
    MW_PATROL_CHASE,
    MW_PATROL_COOLDOWN,
    MW_PATROL_ESCAPED,
    MW_PATROL_BUSTED
} MwPatrolPhase;

typedef struct {
    MwPatrolPhase phase;
    MwPursuitOwner owner;
    MwPursuitEngagement engagement;
    float busted_timer;
    uint32_t level_key;
} MwPatrolState;

/* Zero initialization is idle. Reset only after consuming an outcome. */
void mw_patrol_reset(MwPatrolState *state);
bool mw_patrol_begin(MwPatrolState *state,const MwPursuitOwnerLevel *level);

/* Advance once for an admitted simulation frame. Hold the state if world
   or sight queries fail. Speed is a magnitude. nearest_2d is the distance
   to an arrest-capable officer on this deck. FLT_MAX denotes no officer.
   Seen is a positive observation from any active officer. Terminal phases
   remain latched so the caller can retry an unsuccessful profile commit. */
bool mw_patrol_step(MwPatrolState *state,const MwPursuitOwnerLevel *level,
                    float dt,float speed_mps,float nearest_3d,float nearest_2d,
                    bool seen,bool hiding);

/* Live roster uses source world axes and individual sight ages. */
bool mw_patrol_step_roster(MwPatrolState *state,const MwPursuitOwnerLevel *level,
    float dt,float speed,const MwPursuitCopObservation *cops,size_t count,
    const float target[3],bool hiding);

#endif
