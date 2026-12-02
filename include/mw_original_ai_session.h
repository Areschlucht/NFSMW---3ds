#ifndef MW_ORIGINAL_AI_SESSION_H
#define MW_ORIGINAL_AI_SESSION_H
#include "mw_original_ai_physics.h"
#include "mw_driving_session.h"
/* Strategy/nav/road observations belong to the actual owner. Called after
   source body/world integration and owner cache update; must not mutate live
   driver, engine or session. False rejects the whole physical tick. */
typedef bool (*MwOriginalAIObservation)(void *,const MwVehicleRuntimeState *,
    const MwVehicleSourceContext *,const MwVehicleRuntimeInput *,
    MwOriginalRaceAISteeringInput *,bool *is_staging);
typedef struct {
    MwOriginalRaceAIDriverState *driver;
    MwOriginalAIObservation observe;
    void *context;
    MwOriginalAIPhysicsPlan trial;
    bool bound,prepared,normalized;
} MwOriginalAISession;
/* Adapter and committed driver stay at stable addresses until detached.
   No AI route/strategy or fake ground provider is created by binding. */
bool mw_original_ai_session_bind(MwOriginalAISession *,MwDrivingSession *,
    MwOriginalRaceAIDriverState *,MwOriginalAIObservation,void *);
bool mw_original_ai_session_unbind(MwOriginalAISession *,MwDrivingSession *);
#endif
