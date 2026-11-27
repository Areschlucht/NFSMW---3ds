#ifndef MW_NIS_VEHICLE_BODY_H
#define MW_NIS_VEHICLE_BODY_H
#include "mw_vehicle_dynamics.h"
#include "mw_vehicle_body_spec.h"
#include "mw_vehicle_source.h"
#include "mw_vehicle_initialization.h"
/* Body/suspension assets only: traffic NIS cars must not fabricate induction,
   engine or a normal-racer NVR powertrain. All data copied during loading. */
typedef struct {
    uint32_t physical_key,model_key;
    MwOriginalRigidBodyParameters body;
    MwVehicleBodySpec spec;
    MwVehicleSourceParams owner;
    MwVehicleDynamicsParams wheels;
    float model_offset[3];
} MwNisVehicleBodyProfile;
bool mw_nis_vehicle_body_open(MwNisVehicleBodyProfile *,
    const void *nbi,size_t,const void *nbs,size_t,const void *nvp,size_t,
    const void *ndp,size_t,const void *bounds,size_t);
/* Loading-only; resolves physics/body-bindings.ndb and actual perprofile
   NBI/NBS/NVP/NDP/BND. No normal powertrain/runtime file is requested. */
bool mw_nis_vehicle_body_load(MwNisVehicleBodyProfile *,const char *asset_root,
    uint32_t physical_key,char *error,size_t error_capacity);
/* Source construction/ground placement from real profile and shared original
   world query hooks. Caller initializes its shared placement WWorldPos using
   THIS profile's physical halfheight before obtaining these hooks. */
bool mw_nis_vehicle_body_reset(const MwNisVehicleBodyProfile *,
    const MwVehicleGroundPlacementHooks *,const float native_position[3],
    const float native_forward[3],MwOriginalRigidBody *,MwVehicleBodyInitialization *);
/* Complete normal-miss contract: executiontrue commits the actual source
   fallback pose too; *source_ready carries original SetVehicleOnGround bool.
   Missing queries/invalid data fail execution without modifying outputs. */
bool mw_nis_vehicle_body_reset_result(const MwNisVehicleBodyProfile *,
    const MwVehicleGroundPlacementHooks *,const float native_position[3],
    const float native_forward[3],MwOriginalRigidBody *,MwVehicleBodyInitialization *,bool *source_ready);
#endif
