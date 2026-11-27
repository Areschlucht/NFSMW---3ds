#ifndef MW_CAREER_REWARDS_H
#define MW_CAREER_REWARDS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum {MW_REWARD_CARDS=6,MW_REWARD_INVENTORY=63,MW_REWARD_PARTS=139,
    MW_REWARD_SAVE_BYTES=1024,MW_REWARD_CAREER_CARS=25};
enum {MW_REWARD_PINK_SLIP=18,MW_REWARD_CASH=19,MW_REWARD_VINYL=14};
/* Exact original Physics::Upgrades::Type indices from debug metadata. */
enum {MW_REWARD_UPGRADE_TIRES,MW_REWARD_UPGRADE_BRAKES,MW_REWARD_UPGRADE_CHASSIS,
    MW_REWARD_UPGRADE_TRANSMISSION,MW_REWARD_UPGRADE_ENGINE,
    MW_REWARD_UPGRADE_INDUCTION,MW_REWARD_UPGRADE_NOS};
typedef struct {const unsigned char *data;size_t bytes;uint32_t crc;} MwCareerRewardsPack;
typedef struct {uint32_t source_key,type,value,category_icon,icon,name;} MwCareerRewardCard;
typedef struct {uint32_t type,value,usable;} MwCareerRewardInventory;
typedef struct {
    char model[32],preset[32];
    uint64_t frontend_key,vehicle_key;
    uint32_t filter_bits,physics_level,parts[MW_REWARD_PARTS];
    uint32_t upgrade_levels[7]; /* actual presetride fields, indexed above */
} MwCareerRewardCar;
typedef struct {
    uint32_t alias_id,pack_crc,event,defeated_bin,prng_before,prng_after,selected_mask;
    bool confirmed;
    MwCareerRewardCard cards[MW_REWARD_CARDS];
    MwCareerRewardInventory owned[MW_REWARD_INVENTORY];
} MwCareerRewardState;
typedef enum {MW_REWARD_EFFECT_INVENTORY=1,MW_REWARD_EFFECT_CASH,MW_REWARD_EFFECT_CAR} MwCareerRewardEffect;
typedef struct {
    /* Exact identity for idempotent external ownership/cash persistence. */
    uint32_t alias_id,event,slot,source_key;
    MwCareerRewardEffect effect;
    uint32_t type,value,inventory_slot,create_filter_bits,owned_filter_or;
    bool inventory_full; /* original full inventory silently stores nothing */
    MwCareerRewardCar car; /* only meaningful for PINK_SLIP */
} MwCareerRewardCommand;
bool mw_career_rewards_pack_open(MwCareerRewardsPack *,const void *,size_t);
bool mw_career_rewards_car(const MwCareerRewardsPack *,unsigned defeated_bin,MwCareerRewardCar *);
bool mw_career_rewards_event(const MwCareerRewardsPack *,unsigned defeated_bin,uint32_t *event);
/* Exact original bRandom(limit,&state), including old-state modulus output.
   limit0 leaves state unchanged and returns0. No native/libc RNG is used. */
bool mw_career_rewards_random(uint32_t limit,uint32_t *state,uint32_t *value);
/* Called only when actual first-win career result issues the marker AwardArray.
   The original last marker-race event and six records must match the packet.
   Owns persistent inventory snapshot and exact source category ordering/three
   mystery-card swaps. Caller commits prng_after to its source-global RNG only
   when construction succeeds; loading an existing offer must not reshuffle.
   original_mode2, placing1 and first_event_win=true are mandatory. */
bool mw_career_rewards_prepare(MwCareerRewardState *,const MwCareerRewardsPack *,
    uint32_t alias_id,unsigned defeated_bin,uint32_t event,bool first_event_win,
    unsigned placing,unsigned original_mode,uint32_t source_prng,
    const MwCareerRewardInventory owned[MW_REWARD_INVENTORY]);
/* Produces a complete TRIAL state and actual source outcome. Does not change
   input. Inventory numeric insertion is already applied to trial. Cash or full
   preset-car ownership must be applied by the actual external owner. Persist
   owner+trial atomically before publishing trial; failure must retain input.
   A pink slip is not satisfied by selecting the base model without preset
   parts/upgrades/source vehicle/filter state. Exactly two selections allowed. */
bool mw_career_rewards_choose(const MwCareerRewardState *,const MwCareerRewardsPack *,
    unsigned slot,MwCareerRewardState *trial,MwCareerRewardCommand *);
unsigned mw_career_rewards_selected(const MwCareerRewardState *);
/* Original UI asks for confirmation after two committed choices. Only actual
   accepted confirmation acknowledges TempSelection clear and flow continuation. */
bool mw_career_rewards_ready_to_confirm(const MwCareerRewardState *);
bool mw_career_rewards_confirm(MwCareerRewardState *);
bool mw_career_rewards_done(const MwCareerRewardState *);
/* Original inventory numeric helpers, including vinyl-value0 wildcard COUNT
   and exact-value consumption. No item is invented when a provider is absent. */
unsigned mw_career_rewards_inventory_count(const MwCareerRewardState *,unsigned type,uint32_t value);
bool mw_career_rewards_inventory_use(MwCareerRewardState *,unsigned type,uint32_t value);
bool mw_career_rewards_save(const MwCareerRewardState *,const MwCareerRewardsPack *,void *,size_t);
bool mw_career_rewards_load(MwCareerRewardState *,const MwCareerRewardsPack *,uint32_t alias_id,const void *,size_t);
#endif
