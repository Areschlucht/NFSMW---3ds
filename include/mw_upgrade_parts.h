#ifndef MW_UPGRADE_PARTS_H
#define MW_UPGRADE_PARTS_H
#include "mw_upgrade_blend.h"
/* NUP1 is private source pvehicle part-map/reference data. Borrow immutable
   bytes for the lifetime of the view. Package types match source0..6. */
typedef struct {const unsigned char *data;size_t bytes;uint32_t count;} MwUpgradeParts;
typedef struct {
 uint32_t physical_key,source_type,class_key,reference_field,maximum_field,
          current_field,junkman_field;
 int32_t maximum_level;
 uint32_t reference_count;
} MwUpgradePart;
typedef struct {MwUpgradePart part;MwUpgradePlan plan;uint32_t lower_key,upper_key;} MwUpgradeResolved;
bool mw_upgrade_parts_open(MwUpgradeParts *,const void *,size_t);
/* Lookup failure preserves output. maximum_level is the source integer
   attribute, never reference_count-1 or a package's global unlock level. */
bool mw_upgrade_parts_get(const MwUpgradeParts *,uint32_t physical_key,uint32_t source_type,MwUpgradePart *);
bool mw_upgrade_parts_reference(const MwUpgradeParts *,uint32_t physical_key,uint32_t source_type,uint32_t index,uint32_t *key);
/* Resolves actual source installed-level plan/endpoints. Interior plans still
   require full typed Attrib graph generation; this does not install a part.
   Non-blend plans have zero endpoint keys. Invalid/null endpoints reject. */
bool mw_upgrade_parts_plan(const MwUpgradeParts *,uint32_t physical_key,uint32_t source_type,
 int32_t current_level,int32_t requested_level,MwUpgradeResolved *);
#endif
