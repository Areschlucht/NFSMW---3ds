#ifndef MW_ORIGINAL_AI_PHYSICS_H
#define MW_ORIGINAL_AI_PHYSICS_H
#include "mw_original_race_ai.h"
#include "mw_vehicle_source.h"

/* A staged original OnDriving result. No live engine or driver is mutated.
   Caller publishes next_driver only after the encompassing physical tick and
   world/event transaction commits. Destination/speed/nav inputs remain actual
   owner outputs; this module does not construct an AI strategy. */
typedef struct {
    MwOriginalRaceAIDriverState next_driver;
    MwOriginalRaceAIDriverOutput trace;
    MwVehicleRuntimeInput input;
    MwPhysicsTransmissionShiftState original_transmission,resulting_transmission;
    uint32_t physical_key;
    bool gear_requested,prepared;
    unsigned requested_gear;
} MwOriginalAIPhysicsPlan;
bool mw_original_ai_physics_prepare(const MwOriginalRaceAIDriverState *,
    const MwOriginalRaceAISteeringInput *,bool is_staging,
    const MwVehicleSourceContext *,const MwVehicleRuntimeParams *,
    const MwVehicleRuntimeState *,const MwVehicleRuntimeInput *template_input,
    MwOriginalAIPhysicsPlan *);
/* Invoke the actual mw_vehicle_source_produce ONCE with plan.input, then bind
   its normalized output here. Only admitted AI owners can authorize the staged
   shift. The runtime later commits that gear once, through its existing source
   request path; raw input.gear_requested remains false. Atomic on failure. */
bool mw_original_ai_physics_bind(const MwOriginalAIPhysicsPlan *,
    const MwVehicleSourceContext *,const MwVehicleRuntimeState *,
    MwVehicleRuntimeProduced *);
#endif
