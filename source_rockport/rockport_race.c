#include "rockport_race.h"

static bool player_knocked_out;
static MwRaceKnockoutParticipant knockout_roster[MW_RACE_FRAME_MAX_RACERS];
static MwRaceFrameMotion knockout_motion[MW_RACE_FRAME_MAX_RACERS];
static size_t knockout_count;
static unsigned knockout_effects;
static bool knockout_effects_active;
static bool knockout_begin(void *context){(void)context;if(knockout_effects_active)return false;knockout_effects_active=true;knockout_effects=0;return true;}
static bool knockout_apply(void *context,uint32_t index,uintptr_t actor){(void)context;if(!knockout_effects_active||index>=knockout_count||knockout_roster[index].actor!=actor)return false;knockout_effects|=1u<<index;return true;}
static void knockout_commit(void *context){(void)context;knockout_effects_active=false;}
static void knockout_abort(void *context){(void)context;knockout_effects_active=false;knockout_effects=0;}
static const MwRaceKnockoutHooks knockout_hooks={knockout_begin,knockout_apply,knockout_commit,knockout_abort,NULL};

void rockport_race_reset(void)
{
    player_knocked_out = false;
    knockout_count = knockout_effects = 0;
    knockout_effects_active = false;
}

bool rockport_race_admit(MwRaceSession *session, MwOpeningActors *actors, DriveState *player)
{
    if (actors->race.count >= MW_RACE_FRAME_MAX_RACERS) return false;
    knockout_count = actors->race.count + 1;
    knockout_roster[0] = (MwRaceKnockoutParticipant){
        (uintptr_t)player, 0, &session->progress, &player_knocked_out, true};
    for (unsigned i = 0; i < actors->race.count; ++i) {
        MwRaceAIActor *a = actors->race.actors + i;
        knockout_roster[i+1] = (MwRaceKnockoutParticipant){
            (uintptr_t)a, a->spec.key, &a->progress, &a->knocked_out, a->admitted};
    }
    return mw_race_session_knockout_admit(session, knockout_roster, knockout_count);
}

static void position(float out[3], const DriveState *car, float height, const float origin[3])
{
    out[0] = car->x + origin[0];
    out[1] = -(car->z + origin[2]);
    out[2] = height + origin[1];
}

bool rockport_race_motion(MwOpeningActors *actors, DriveState *player, float height,
    const DriveState *previous, float old_height, const float origin[3],
    uint64_t elapsed, MwRaceAIDrive drive, void *surface)
{
    MwOpeningActorsWork work = {0};
    float source[3];
    position(source, player, height, origin);
    (void)mw_opening_actors_pause(actors, false);
    if (!actors->race.external_progress)
        return mw_opening_actors_update(actors, player, height, source, 1, elapsed, drive, surface, &work);

    if (actors->race.count >= MW_RACE_FRAME_MAX_RACERS) return false;
    knockout_motion[0] = (MwRaceFrameMotion){.actor=(uintptr_t)player, .radius=1};
    position(knockout_motion[0].from_source, previous, old_height, origin);
    position(knockout_motion[0].to_source, player, height, origin);
    for (unsigned i = 0; i < actors->race.count; ++i) {
        MwRaceAIActor *a = actors->race.actors + i;
        knockout_motion[i+1] = (MwRaceFrameMotion){.actor=(uintptr_t)a, .radius=1};
        position(knockout_motion[i+1].from_source, &a->motion, a->height, origin);
    }
    if (!mw_opening_actors_update_frame(actors, player, height, source, 1, elapsed, drive, surface, &work))
        return false;
    for (unsigned i = 0; i < actors->race.count; ++i) {
        MwRaceAIActor *a = actors->race.actors + i;
        position(knockout_motion[i+1].to_source, &a->motion, a->height, origin);
    }
    return true;
}

bool rockport_knockout_step(MwPlayableRace *race, MwOpeningActors *actors, DriveState *player,
                            uint64_t elapsed, MwRaceFrameResult *result)
{
    if (knockout_count != actors->race.count + 1 ||
        !mw_race_frame_step(race, (uintptr_t)player, knockout_motion, knockout_count,
                            elapsed, knockout_roster, &knockout_hooks, result)) return false;
    for (unsigned i = 1; i < knockout_count; ++i) {
        if (!(knockout_effects & (1u << i))) continue;
        DriveState *car = &actors->race.actors[i-1].motion;
        car->speed = car->lateral_speed = car->yaw_rate = 0;
    }
    return true;
}

unsigned rockport_finish_rank(const MwOpeningActors *actors, const MwRaceProgress *progress,
                              const float source[3], bool eliminated)
{
    unsigned rank = 0;
    if (eliminated) {
        rank = 1;
        for (unsigned i = 0; i < actors->race.count; ++i)
            if (!actors->race.actors[i].knocked_out) ++rank;
    } else if (actors->running) {
        (void)mw_opening_actors_rank(actors, progress, source, &rank);
    }
    return rank;
}
