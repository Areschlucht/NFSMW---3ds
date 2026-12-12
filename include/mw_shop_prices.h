#ifndef MW_SHOP_PRICES_H
#define MW_SHOP_PRICES_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Private original FECarPartInfo records; no currency, stock or source data
   is embedded in the native executable. Immutable view borrows the packet. */
typedef struct {const unsigned char *data;size_t bytes;uint32_t count;} MwShopPrices;
typedef struct {uint32_t entity,level,source_word_4;float source_cost;uint32_t cost;} MwShopPrice;
bool mw_shop_prices_open(MwShopPrices *,const void *,size_t);
bool mw_shop_prices_get(const MwShopPrices *,uint32_t index,MwShopPrice *);
/* Original MapPerfPkgToUnlockable8017B7D4; source type0..6 maps entity4..10.
   Invalid type returns0 exactly as source. */
uint32_t mw_shop_performance_entity(int32_t source_type);
/* Returns1 found,0 original missing-entry cost0,negative invalid. Miss clears
   only cost; failure preserves output. Does not mean purchasable/unlocked. */
int mw_shop_price(const MwShopPrices *,uint32_t entity,int32_t level,uint32_t *cost);
int mw_shop_performance_price(const MwShopPrices *,int32_t source_type,int32_t level,uint32_t *cost);
/* CarCustomizeManager::GetMaxPackages803B15A0 and GetPartPrice803B0E94.
   Actual package count comes from GetNumPackages803B15F0, which calls
   Physics::Upgrades::GetMaxLevel80222F20 on the car's source pvehicle.
   This is not the reference-array count. Reject requests outside the original
   normal performance list1..actualMaximum; output is unchanged on rejection. */
bool mw_shop_performance_global_level(int32_t source_type,int32_t actual_maximum,
    int32_t requested_level,int32_t *global_level);
int mw_shop_performance_vehicle_price(const MwShopPrices *,int32_t source_type,
    int32_t actual_maximum,int32_t requested_level,int32_t *global_level,uint32_t *cost);
/* Actual mutable unlock producers are explicit: TheUnlockData[entity].byte0,
   gMaxPartLevels[entity], global8041EEB0, active profile+E8 bit14 and+9118.
   No blacklist-number inference. Caller must supply the live original values. */
typedef struct {
 int8_t actual_unlock_level;uint8_t actual_max_part_level;
 bool global_8041eeb0,profile_e8_bit14,profile_9118;
} MwShopUnlockState;
/* CareerUnlocker.IsUnlockableUnlocked8017A6B8. This does not resolve a car's
   compatible parts or produce/update the mutable source state above. */
bool mw_shop_career_level_unlocked(const MwShopUnlockState *,int32_t source_level,
 bool include_backroom,bool *unlocked);
enum {MW_SHOP_UNLOCK_ENTITIES=57};
/* Exact mutable TheUnlockData byte layout and gMaxPartLevels ownership. */
typedef struct {uint8_t records[MW_SHOP_UNLOCK_ENTITIES][8],maximum[MW_SHOP_UNLOCK_ENTITIES];bool initialized;} MwShopUnlockBank;
void mw_shop_unlock_default(MwShopUnlockBank *);
/* Actual UnlockUnlockableThing801797C4. Negative levels clamp0, values store
   their low byte, filter bit1 takes precedence over bit2. Source command
   delivery/order and persistence remain caller-owned; no bin inference. */
bool mw_shop_unlock_apply(MwShopUnlockBank *,uint32_t entity,uint32_t source_filter,int32_t source_level);
/* ClearAllNewStatus8017C624: clear source new markers for filters2 then1
   across all57 entities; preserve actual unlock levels/maxima. */
bool mw_shop_unlock_clear_new(MwShopUnlockBank *);
/* AwardUnlockUpgrade8017C528: actual gameplay upgrade-type string and level,
   including decals1/2/3 entity remapping; source career filter2. Unknown types
   are a completed no-op. Invalid ownership leaves bank/applied unchanged. */
bool mw_shop_award_upgrade(MwShopUnlockBank *,const char *source_type,
    int32_t source_level,bool *applied);
bool mw_shop_career_state(const MwShopUnlockBank *,uint32_t entity,bool global_8041eeb0,
 bool profile_e8_bit14,bool profile_9118,MwShopUnlockState *);
#endif
