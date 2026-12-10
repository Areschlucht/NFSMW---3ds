#ifndef MW_CAR_FRONTEND_LIGHT_CONTEXT_H
#define MW_CAR_FRONTEND_LIGHT_CONTEXT_H
#include "mw_original_car_harmonic.h"
typedef struct {const unsigned char *data;size_t bytes;} MwCarFrontendLightContexts;
/* Initial source FE rigs, source garage types1..5. Their three active slots
 * are mode0, so world directions do not depend on camera/position/sun. This
 * is not a fallback for ingame mode2 or later edited/overridden source rigs. */
bool mw_car_frontend_light_contexts_open(MwCarFrontendLightContexts *,const void *,size_t);
/* Original elResetLightContext + elSetupLights world context before the
 * model/camera local-context clone. Caller keeps admitted packet alive. */
bool mw_car_frontend_light_context(const MwCarFrontendLightContexts *,uint32_t garage_type,MwCarHarmonicContext *);
#endif
