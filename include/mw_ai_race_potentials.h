#ifndef MW_AI_RACE_POTENTIALS_H
#define MW_AI_RACE_POTENTIALS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum { MW_AI_POTENTIAL_PLAYERS_MAX=16 };
typedef struct {
    bool ai_present,performance_present;
    float performance[3]; /* actual IVehicle::GetPerformance result */
    float mass,static_grip[2],aero_coefficient,gravity;
    /* Actual IVehicleAI::GetTopSpeed, never a normalized frontend rating. */
    float top_speed;
    /* Actual Physics::Info NosBoost/NosCapacity after its tuning provider. */
    float nos_boost,nos_capacity;
} MwAIRacePotentialVehicle;
typedef struct {
    bool manager_present,event_present,perpetrator_racer_present,perpetrator_attrib_present;
    int32_t manager_mode;
    float event_skill; /* actual opponent runtime B1ECE070, default0 if absent */
    bool pursuit,flee;
    MwAIRacePotentialVehicle owner;
    const MwAIRacePotentialVehicle *players;size_t player_count;
} MwAIRacePotentialsInput;
typedef struct {
    float performance_bias[3];
    float nos_capability,usable_nos,bottle_time,start_grip,end_grip,top_speed;
} MwAIRacePotentials;
/* Original AIActionRace::ComputePotentials800184A0. The list is the original
   VEHICLE_PLAYERS list, not the AI opponent roster. Bias is retained when the
   career branch has no successful player performance getter. Finite supported
   domain only; missing physical providers do not become fabricated defaults.
   State changes atomically and performs no allocation/file IO. */
bool mw_ai_race_compute_potentials(const MwAIRacePotentialsInput *,MwAIRacePotentials *);
/* Source-bound stock physical providers and original ComputeAccelerationTable
   constructor outputs. Borrowed immutable NAP1 bytes; upgrades/tunings need
   their actual runtime values rather than relabelling stock as modified. */
typedef struct {const unsigned char *data;size_t bytes;uint32_t count,skills;} MwAIRacePotentialPack;
bool mw_ai_race_potential_pack_open(MwAIRacePotentialPack *,const void *,size_t);
bool mw_ai_race_potential_stock(const MwAIRacePotentialPack *,uint32_t physical_key,
    MwAIRacePotentialVehicle *,float acceleration_table[10],bool *table_valid);
bool mw_ai_race_potential_skill(const MwAIRacePotentialPack *,uint32_t opponent_key,float *);
#endif
