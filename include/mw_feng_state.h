#ifndef MW_FENG_STATE_H
#define MW_FENG_STATE_H
#include "mw_feng_package.h"
#include "mw_feng_key.h"
#include "mw_feng_transform.h"
/* Caller-owned scratch is allowed to change on failure. Published object state
 * is transactional: any invalid/unsupported track leaves it wholly unchanged.
 * Source object bytes, state output, staging and key storage must not overlap. */
typedef struct {
    void *staging;
    size_t staging_bytes;
    MwFengKey *keys;
    size_t key_capacity;
} MwFengStateScratch;
enum {
    MW_FENG_STATE_INVALID=0, MW_FENG_STATE_OK=1,
    MW_FENG_STATE_UNSUPPORTED=-1, MW_FENG_STATE_MISSING_SCRIPT=-2,
    MW_FENG_STATE_SCRATCH_TOO_SMALL=-3
};
#define MW_FENG_INIT_SCRIPT_ID 0x001744b3u
int mw_feng_state_find_script(const MwFengObject *,uint32_t id,MwFengScriptView *);
/* Scratch bytes equal script.object_data_bytes, key capacity is the largest
 * individual track's key count. Output requirements are preserved on error. */
bool mw_feng_state_requirements(const MwFengScriptView *,size_t *bytes,size_t *keys);
/* Convert all original static little-endian 32-bit words to native-endian
 * bytes. Includes image/type-specific data beyond the 68-byte base. */
int mw_feng_state_static(const MwFengObject *,void *state,size_t state_bytes);
/* Apply one selected script at the supplied original time, in track order.
 * No chain, event or script-time advancement is inferred. */
int mw_feng_state_apply(const MwFengObject *,const MwFengScriptView *,int32_t time_units,
    const MwFengKeyMath *,void *state,size_t state_bytes,MwFengStateScratch *);
/* Original package-load initialization: static data, selected INIT, CurTime0,
 * and FEKeyInterp at time0 for each track. Library references are unsupported. */
int mw_feng_state_initialize(const MwFengObject *,const MwFengKeyMath *,
    void *state,size_t state_bytes,MwFengStateScratch *);
/* Copy the complete base state without casting potentially unaligned bytes. */
bool mw_feng_state_object_data(const void *state,size_t bytes,MwFengObjectData *);
#endif
