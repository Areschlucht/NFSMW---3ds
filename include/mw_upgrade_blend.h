#ifndef MW_UPGRADE_BLEND_H
#define MW_UPGRADE_BLEND_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef enum {MW_UPGRADE_UNCHANGED,MW_UPGRADE_DOWNGRADE,MW_UPGRADE_BLEND} MwUpgradeAction;
typedef struct {
    MwUpgradeAction action;
    int32_t level;
    uint32_t lower_index,upper_index;
    float fraction;
    /* PUPartNode bypasses per-field interpolation at endpoint fractions.
       True selects upper_index directly, preserving signed-zero/field types. */
    bool use_upper_directly;
} MwUpgradePlan;
/* Numeric SetLevel/UpgradeInternal admission and endpoint policy. max_level
   is the ACTUAL pvehicle maximum-level attribute, not reference_count-1.
   This does not resolve references, mutate an Attrib instance or commit a car. */
bool mw_upgrade_plan(int32_t current_level,int32_t requested_level,
    int32_t actual_max_level,uint32_t reference_count,MwUpgradePlan *);
/* ApplyPreset clamps to the actual maximum before calling SetLevel. */
bool mw_upgrade_preset_plan(int32_t current_level,int32_t preset_level,
    int32_t actual_max_level,uint32_t reference_count,MwUpgradePlan *);
/* Original scalar BlendParts80229FE8, integer8022A110, AxlePair802219A0.
   Inputs are actual resolved endpoint elements. Missing elements have the
   source zero default, represented by NULL. Output is transactional on error.
   Integer overflow/nonfinite values are rejected, not a claim about FPSCR. */
bool mw_upgrade_blend_float(const float *lower,const float *upper,float fraction,float *);
bool mw_upgrade_blend_int(const int32_t *lower,const int32_t *upper,float fraction,int32_t *);
bool mw_upgrade_blend_axles(const float lower[2],const float upper[2],float fraction,float out[2]);
#endif
