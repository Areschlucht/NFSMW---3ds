#ifndef MW_NIS_VEHICLE_PLAN_H
#define MW_NIS_VEHICLE_PLAN_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {const unsigned char *data;size_t bytes;uint32_t scenes,actors,actor_at,string_at;} MwNisVehiclePlan;
typedef struct {uint32_t physical_key,model_key;const char *model;} MwNisVehiclePlanActor;
/* Source-bound special-vehicle constructors for six opening camera scenes.
   These are cop registry slots8..15, not a replacement racer/player ordering. */
bool mw_nis_vehicle_plan_open(MwNisVehiclePlan *,const void *,size_t);
bool mw_nis_vehicle_plan_scene(const MwNisVehiclePlan *,uint32_t scene_hash,
    int32_t *source_mode,unsigned *count);
bool mw_nis_vehicle_plan_actor(const MwNisVehiclePlan *,uint32_t scene_hash,
    unsigned police_slot,MwNisVehiclePlanActor *);
#endif
