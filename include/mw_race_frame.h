#ifndef MW_RACE_FRAME_H
#define MW_RACE_FRAME_H
#include "mw_playable_race.h"
enum {MW_RACE_FRAME_MAX_RACERS=4,MW_RACE_FRAME_MAX_CROSSINGS=256};
typedef struct {
    uintptr_t actor;
    float from_source[3],to_source[3],radius;
} MwRaceFrameMotion;
typedef struct {
    unsigned crossed,lap_notifications,eliminated;
    bool player_finished,player_knocked_out;
    double finish_fraction;
} MwRaceFrameResult;
/* Native swept-trigger adapter, not the original actor narrowphase. Physical
   motion must already be admitted, without advancing any participant's race
   progress. Every gate is dispatched in segment-time order; exact ties use
   admitted source roster order. Knockouts settle before any later crossing.

   Outer hooks stage one COMPLETE frame, not one lap. apply receives original
   elimination requests in order; commit runs once after all native progress,
   timer and knockout updates succeed. abort must discard all external staged
   effects. All native bindings/session/playable/output roll back on failure.
   Already-eliminated actors retain frozen clocks and cannot cross more gates.
   Borrowed roster/progress addresses must remain stable. */
bool mw_race_frame_step(MwPlayableRace *,uintptr_t player_actor,
    const MwRaceFrameMotion *,size_t count,uint64_t elapsed_us,
    const MwRaceKnockoutParticipant *,const MwRaceKnockoutHooks *,MwRaceFrameResult *);
#endif
