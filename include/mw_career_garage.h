#ifndef MW_CAREER_GARAGE_H
#define MW_CAREER_GARAGE_H
#include "mw_career.h"
#include "mw_career_rewards.h"
#include "mw_vehicle_catalog.h"
enum {MW_CAREER_GARAGE_CARS=25,MW_CAREER_GARAGE_SAVE_BYTES=19328};
#define MW_CAREER_GARAGE_NONE UINT32_MAX
/* Native ownership handles index the owned subset, not source process pointers
   or the original 200-slot table's stock/preset template rows. */
typedef enum {MW_GARAGE_EMPTY,MW_GARAGE_FACTORY,MW_GARAGE_RIVAL_PRESET} MwCareerGarageKind;
typedef struct {
    MwCareerGarageKind kind;
    uint32_t filter_bits,frontend_key,ecar_key,purchase_cost;
    uint32_t reward_event,reward_slot,preset_handle;
    /* FACTORY means actual original stock/default recipe; parts[] is not a
       fabricated resolved139-slot list. RIVAL_PRESET carries every source part
       and performance level and must not render/drive as an ordinary base car. */
    MwCareerRewardCar car;
} MwCareerGarageCar;
enum { MW_IMPOUND_LIMIT=3,MW_IMPOUND_WAIT=5 };
typedef struct { uint8_t strikes,evades,wait; } MwImpound;
typedef struct {
    uint32_t alias_id,count,selected,first_frontend_key;
    MwImpound impound[MW_CAREER_GARAGE_CARS];
    MwCareerGarageCar cars[MW_CAREER_GARAGE_CARS];
} MwCareerGarage;
typedef struct {
    const MwCareerPack *opening;
    const MwVehicleCatalog *vehicles;
    const MwCareerRewardsPack *rewards;
} MwCareerGarageSources;
/* Requires actual completed first purchase; does not charge its price again. */
bool mw_career_garage_start(MwCareerGarage *,const MwCareerGarageSources *,const MwCareer *opening);
bool mw_career_garage_get(const MwCareerGarage *,uint32_t handle,MwCareerGarageCar *);
bool mw_career_garage_nth(const MwCareerGarage *,unsigned index,uint32_t *handle,MwCareerGarageCar *);
bool mw_career_garage_select(MwCareerGarage *,uint32_t handle);
/* Actual logical ownership provider: creates/preserves full preset metadata,
   source creation/owned filters and exact reward identity, bounded25 slots.
   Existing identical Alias/event/slot is idempotent. Failure leaves state/out
   unchanged. It does not select the awarded car automatically. */
bool mw_career_garage_add_reward(MwCareerGarage *,const MwCareerGarageSources *,const MwCareerRewardCommand *,uint32_t *handle);
bool mw_career_garage_valid(const MwCareerGarage *,const MwCareerGarageSources *);
bool mw_career_garage_save(const MwCareerGarage *,const MwCareerGarageSources *,void *,size_t);
bool mw_career_garage_load(MwCareerGarage *,const MwCareerGarageSources *,uint32_t alias_id,const void *,size_t);
/* No sell API until the original price/pursuit/history/current-car policy is
   implemented. Deleting a row is not an implementation of selling a car. */
#endif
