#ifndef ROCKPORT_RACE_H
#define ROCKPORT_RACE_H
#include "mw_opening_actors.h"
#include "mw_race_frame.h"

/* Stable storage for the active session's borrowed knockout participants. */
void rockport_race_reset(void);
bool rockport_race_admit(MwRaceSession *, MwOpeningActors *, DriveState *);
bool rockport_race_motion(MwOpeningActors *, DriveState *, float height,
    const DriveState *previous, float old_height, const float origin[3],
    uint64_t elapsed, MwRaceAIDrive, void *surface);
bool rockport_knockout_step(MwPlayableRace *, MwOpeningActors *, DriveState *,
                            uint64_t elapsed, MwRaceFrameResult *);
unsigned rockport_finish_rank(const MwOpeningActors *, const MwRaceProgress *,
                              const float position[3], bool eliminated);
#endif
