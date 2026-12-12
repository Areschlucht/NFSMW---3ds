#ifndef MW_SHOP_AWARDS_H
#define MW_SHOP_AWARDS_H
#include "mw_shop_baseline.h"
#include "mw_shop_prices.h"
/* Private original, explicitly part-classified baseline award records. This
   packet does not admit the general EAwardUpgrade car-award branch. */
typedef struct {const unsigned char *data;size_t bytes;uint32_t count;} MwShopAwards;
typedef struct {uint32_t key;int32_t level;const char *type;} MwShopAward;
bool mw_shop_awards_open(MwShopAwards *,const void *,size_t);
bool mw_shop_awards_find(const MwShopAwards *,uint32_t key,MwShopAward *);
/* Only after actual EEnterBin admission. Clear new markers and consume that
   bin's ordered original part awards on a copy. Missing records, incompatible
   source identities or any rejection preserve output, including late failure.
   This owns no career/save/bin transition or part purchase/install. */
bool mw_shop_baseline_apply_parts(const MwShopBaseline *,const MwShopAwards *,
    uint32_t bin,const MwShopUnlockBank *committed,MwShopUnlockBank *out);
#endif
