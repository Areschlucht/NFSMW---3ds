#ifndef MW_DRIVING_SESSION_H
#define MW_DRIVING_SESSION_H
#include "mw_driving_backend.h"
#include "mw_vehicle_source.h"
#include "mw_vehicle_body_spec.h"
#include "mw_vehicle_initialization.h"
#include "mw_wheel_world.h"

enum { MW_DRIVING_SESSION_SURFACES=256 };
/* Source-owned mutable values outside the numerical backend. This can be
   copied for a trial; backend parameters/actors must never be copied here. */
typedef struct {
    MwVehicleSourceContext source;
    MwVehicleBodyInitialization body;
    MwWheelWorld wheels;
    float tire_heat;
} MwDrivingSessionFrame;
typedef struct {
    /* Mandatory real world transaction. begin stages independently owned cache
       storage and supplies its source-ordered triangle view through frame.
       Keep the committed buffers intact until commit; abort restores external
       world/event state. An empty successful callback is not a world port. */
    bool (*begin)(void *,MwVehicleWorldActor *,const MwVehicleRuntimeState *,
        MwDrivingSessionFrame *);
    /* Called after source force reset/gravity seeding. Implement the complete
       source OnEndFrame: collider update, clear flag4, contacts/constraints,
       drag, vehicle sleep and final clear0x400. Unsupported branches reject.
       The actual source body spec/initialization are passed explicitly. */
    bool (*end_body)(void *,MwVehicleWorldActor *,const MwOriginalRigidBody *,
        MwOriginalRigidBody *,float,const MwVehicleBodySpec *,
        MwDrivingSessionFrame *);
    /* Called after Wheel::UpdateTime, with the original common-state snapshot
       and current body accumulators. Must implement the remaining original
       tire-heat/sleep/owner commands, staging effects and events until commit. */
    bool (*end_physics)(void *,const MwVehicleRuntimeParams *,
        const MwVehicleRuntimeInput *,const MwVehicleRuntimeProduced *,
        MwVehicleRuntimeState *,MwVehicleRuntimeOutput *,MwDrivingSessionFrame *);
    void (*commit)(void *,const MwVehicleRuntimeState *,
        const MwVehicleRuntimeOutput *,const MwDrivingSessionFrame *);
    void (*abort)(void *);
    void *context;
} MwDrivingSessionHooks;
typedef struct {
    MwDrivingBackend *backend; /* borrowed at its final stable address */
    MwVehicleBodySpec spec;
    MwWheelWorldSurface surfaces[MW_DRIVING_SESSION_SURFACES];
    size_t surface_count;
    uint32_t unknown_surface_key;
    MwDrivingSessionFrame committed,trial;
    MwDrivingSessionHooks hooks;
    MwVehicleWorldActor *trial_actor; /* valid only within an admitted tick */
    bool opened,trial_active,physics_finished;
} MwDrivingSession;

/* Zero-initialize the session first. Caller supplies actual constructed/placed
   wheel/body/source state. Copies
   surface scalars; triangle/cache bytes remain owned by the world provider.
   Seed must match the loaded backend's source physical/chassis identities.
   Missing world/tail transactions are refused; this is not a fallback world.
   Keep the session itself at its final address until close. */
bool mw_driving_session_open(MwDrivingSession *,MwDrivingBackend *,
    const MwVehicleBodySpec *,const MwDrivingSessionFrame *,
    const MwDrivingSessionHooks *);
/* Aborts an in-progress external trial. Does not close its borrowed backend. */
void mw_driving_session_close(MwDrivingSession *);
/* Returns fully populated backend callbacks only for an opened session.
   Session callbacks own all external state touched by these numerical phases. */
bool mw_driving_session_callbacks(MwDrivingSession *,MwDrivingCallbacks *);
MwDrivingAdvance mw_driving_session_advance(MwDrivingSession *,
    const MwVehicleRuntimeInput *,float elapsed_seconds,unsigned maximum_ticks);
#endif
