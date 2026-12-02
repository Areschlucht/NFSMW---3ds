#ifndef MW_PERFORMANCE_BANK_H
#define MW_PERFORMANCE_BANK_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum {MW_PERFORMANCE_TYPES=7,MW_PERFORMANCE_RUNTIME_BYTES=1084,MW_PERFORMANCE_WHEEL_BYTES=336,
 MW_PERFORMANCE_MECHANICAL_BYTES=156,MW_PERFORMANCE_BODY_BYTES=352,MW_PERFORMANCE_OWNER_BYTES=112};
/* Private source-derived, structurally validated immutable NPB1 data. */
typedef struct {const unsigned char *data;size_t bytes;uint32_t count;} MwPerformanceBank;
typedef struct {
 unsigned char runtime[MW_PERFORMANCE_RUNTIME_BYTES],wheels[MW_PERFORMANCE_WHEEL_BYTES],
 mechanical[MW_PERFORMANCE_MECHANICAL_BYTES],body[MW_PERFORMANCE_BODY_BYTES],owner[MW_PERFORMANCE_OWNER_BYTES];
 uint32_t physical_key,levels[MW_PERFORMANCE_TYPES];
} MwPerformanceProfile;
bool mw_performance_bank_open(MwPerformanceBank *,const void *,size_t);
bool mw_performance_bank_maximum(const MwPerformanceBank *,uint32_t physical_key,uint32_t source_type,uint32_t *maximum);
/* Compose only proven disjoint source component patches. No allocation, I/O,
   source graph approximation or overlap fallback. Outputs all matching source
   sidecars in one transaction. Failure preserves output. Caller must still
   admit the result through ordinary driving-app profile/body/world checks and
   own the complete installed-level/wallet save transaction. */
bool mw_performance_bank_assemble(const MwPerformanceBank *,uint32_t physical_key,
 const uint32_t levels[MW_PERFORMANCE_TYPES],MwPerformanceProfile *);
#endif
