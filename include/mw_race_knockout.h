#ifndef MW_RACE_KNOCKOUT_H
#define MW_RACE_KNOCKOUT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "mw_race_progress.h"
enum {MW_RACE_KNOCKOUT_MAX_RACERS=16}; /* Native storage bound, not game tuning. */
typedef struct {const unsigned char *data;size_t bytes;uint32_t count;} MwRaceKnockoutPack;
typedef struct {
    uint32_t event,laps,knockouts_per_lap,opponent_count;
    uint32_t opponent_keys[MW_RACE_KNOCKOUT_MAX_RACERS-1];
} MwRaceKnockoutParameters;
/* Source-bound NKP1; copies scalar parameters and exact original Opponents keys.
   Decoding does not grant career availability or supply missing actors. */
bool mw_race_knockout_pack_open(MwRaceKnockoutPack *,const void *,size_t);
bool mw_race_knockout_parameters(const MwRaceKnockoutPack *,uint32_t event,
    MwRaceKnockoutParameters *);
typedef struct {float start_time,total_time;uint32_t running;} MwRaceKnockoutTimer;
typedef struct {
    int32_t completed_laps;
    bool knocked_out,finished_racing;
    MwRaceKnockoutTimer timers[3]; /* Original race/lap/checkpoint timers. */
} MwRaceKnockoutRacer;
typedef struct {
    int32_t original_type,opponents,knockouts_per_lap,finished_lap;
    const MwRaceKnockoutRacer *racers;
    size_t racer_count;
    /* Only true for the actual complete event roster after an admitted lap
       notification has updated its lap times/counters and rankings. */
    bool roster_admitted;
} MwRaceKnockoutInput;
typedef struct {
    int32_t threshold;
    uint32_t completed_count,count;
    uint32_t racer_indices[MW_RACE_KNOCKOUT_MAX_RACERS];
} MwRaceKnockoutPlan;
typedef struct {
    uintptr_t actor;
    uint32_t source_key; /* Player0, then original source Opponents key order. */
    MwRaceProgress *progress;
    bool *knocked_out;
    bool admitted;
} MwRaceKnockoutParticipant;
typedef struct {
    bool (*begin)(void *);
    bool (*apply)(void *,uint32_t roster_index,uintptr_t actor);
    void (*commit)(void *);
    void (*abort)(void *);
    void *context;
} MwRaceKnockoutHooks;
typedef struct {
    MwRaceKnockoutPlan plan;
    uint32_t survivors;
    bool player_knocked_out,player_finished;
} MwRaceKnockoutOutcome;
/* Original Game_NotifyLapFinished knockout selection after StartLap/rank update.
   No guessed distance/rank fallback: supply all original completed-lap states,
   original NumOpponents and KnockoutsPerLap, in original roster index order.
   Each output requests Game_KnockoutRacer(actual actor) and EKnockoutRacer for
   that source racer. Actor resolution/event submission remain real providers.
   No winner, cash, unlock, AI behavior or geometric lap admission is inferred. */
bool mw_race_knockout_plan(const MwRaceKnockoutInput *,MwRaceKnockoutPlan *);
/* Numeric original GRacerInfo::KnockOut, including all three actual GTimer.Stop
   consumers. Source simulation-time getters are supplied separately, in their
   original race/lap/checkpoint call order. Finished racing is a source no-op.
   Changes commit atomically. Recalculation is a command, not a fabricated rank. */
bool mw_race_knockout_apply(MwRaceKnockoutRacer *,const float source_times[3],
    bool *recalculate_rankings);
#endif
