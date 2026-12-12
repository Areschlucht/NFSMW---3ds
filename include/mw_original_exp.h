#ifndef MW_ORIGINAL_EXP_H
#define MW_ORIGINAL_EXP_H
#include <stdbool.h>
/* Original USA GC expf arithmetic, recovered for frontend camera decay.
 * Finite x in [-100,0] only. Rejection preserves *out. No host expf call. */
bool mw_original_exp(float x,float *out);
#endif
