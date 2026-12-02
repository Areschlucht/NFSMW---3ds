#ifndef MW_SHOP_BASELINE_H
#define MW_SHOP_BASELINE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Private original gameplay baseline arrays. Immutable borrowed NSB1 view. */
typedef struct {const unsigned char *data;size_t bytes;} MwShopBaseline;
enum {MW_SHOP_BASELINE_CLEAR_NEW=1,MW_SHOP_BASELINE_AWARD_KEY=2};
typedef struct {uint32_t kind,key;} MwShopBaselineCommand;
bool mw_shop_baseline_open(MwShopBaseline *,const void *,size_t);
bool mw_shop_baseline_count(const MwShopBaseline *,uint32_t bin,uint32_t *);
bool mw_shop_baseline_key(const MwShopBaseline *,uint32_t bin,uint32_t index,uint32_t *);
/* Only call at the admitted EEnterBin baseline boundary: !GetInGameplay and
   actual race-bin lookup succeeded, after source milestone/speedtrap setup.
   Emits ClearAllNewStatus then each nonzero source key in array order.
   This does not resolve EAwardUpgrade's part/car branches, mutate a profile,
   advance bins, persist state or apply commands. Caller owns whole transaction.
   Invalid input/insufficient capacity preserves output and count. */
bool mw_shop_baseline_plan(const MwShopBaseline *,uint32_t bin,
    MwShopBaselineCommand *out,size_t capacity,size_t *count);
#endif
