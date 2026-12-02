#ifndef MW_DRIVING_SESSION_H
#define MW_DRIVING_SESSION_H
#include "mw_driving_backend.h"
#include "mw_vehicle_source.h"
#include "mw_vehicle_body_spec.h"
#include "mw_vehicle_initialization.h"
#include "mw_wheel_world.h"
#include "mw_chassis_tail.h"

enum { MW_DRIVING_SESSION_SURFACES=256 };
/* Source-owned mutable values outside the numerical backend. This can be
   copied for a trial; backend parameters/actors must never be copied here. */
typedef struct {
    MwVehicleSourceContext source;
    MwVehicleBodyInitialization body;
    MwWheelWorld wheels;
    MwChassisJumpState jump;
    float tire_heat;
} MwDrivingSessionFrame;
/* Actual collision-body interface outputs at the task-tail boundary. Do not
   derive these from visual ground height or treat missing queries as false. */
typedef struct {
    float ground_plane[4];
    bool collision_body_present,is_in_ground_contact,has_had_collision;
} MwDrivingSessionWorldTail;
typedef struct {
    /* Mandatory real world transaction. begin stages independently owned cache
       storage and supplies its source-ordered triangle view through frame.
       Keep the committed buffers intact until commit; abort restores external
       world/event state. An empty successful callback is not a world port. */
    bool (*begin)(void *,MwVehicleWorldActor *,const MwVehicleRuntimeState *,
        MwDrivingSessionFrame *);
    /* Called after source force reset/gravity seeding. Implement complete
       source OnEndFrame: state0 updates collider, clears flag4 and performs
       contacts/constraints, drag and vehicle sleep. State1/2 instead update
       actual WWorldPos with keep-valid, retaining flag4. All clear0x400.
       Unsupported branches reject. Actual source spec/init are explicit. */
    bool (*end_body)(void *,MwVehicleWorldActor *,const MwOriginalRigidBody *,
        MwOriginalRigidBody *,float,const MwVehicleBodySpec *,
        MwDrivingSessionFrame *);
    /* Required actual world getter producer. Numeric heat/jump/sleep is owned
       by the session, not this callback. Called after wheel timers and source
       wall-steering field clear. Returning false aborts the complete tick. */
    bool (*tail_world)(void *,const MwVehicleRuntimeState *,
        const MwVehicleRuntimeProduced *,const MwDrivingSessionFrame *,
        MwDrivingSessionWorldTail *);
    void (*commit)(void *,const MwVehicleRuntimeState *,
        const MwVehicleRuntimeOutput *,const MwDrivingSessionFrame *);
    void (*abort)(void *);
    void *context;
    /* Optional owner/effect staging after successful numeric tail. commit
       dispatches actual accumulated owner/wake/effect commands. No backend
       body/params may be mutated here; false aborts the complete tick. */
    bool (*after_tail)(void *,const MwVehicleRuntimeState *,
        const MwVehicleRuntimeOutput *,const MwDrivingSessionFrame *,
        const MwChassisTailOutput *);
    /* Optional additional original owner/gameplay producers before the native
       owner-cache step. Cache arithmetic and its before-behavior placement are
       implemented by the session. Callback may reject unsupported gameplay;
       any changed physics mode follows the source mode policy below. */
    bool (*source_owner)(void *,const MwVehicleRuntimeParams *,
        const MwVehicleRuntimeState *,const MwVehicleRuntimeInput *,
        MwVehicleSourceContext *);
} MwDrivingSessionHooks;
/* Optional behavior owner at the single native source-producer boundary.
   prepare may stage controls, but must preserve clock/NOS/manual-request
   fields consumed elsewhere by the runtime. bind only augments the one
   normalized source result. The owner publishes state only at whole-tick
   commit; every rejected/staged trial receives abort. */
typedef struct {
    bool (*prepare)(void *,const MwVehicleRuntimeParams *,const MwVehicleRuntimeState *,
        const MwVehicleSourceContext *,const MwVehicleRuntimeInput *,MwVehicleRuntimeInput *);
    bool (*bind)(void *,const MwVehicleSourceContext *,const MwVehicleRuntimeState *,
        MwVehicleRuntimeProduced *);
    void (*commit)(void *,const MwVehicleRuntimeState *,const MwVehicleRuntimeOutput *);
    void (*abort)(void *);
    void *context;
} MwDrivingSessionBehavior;
typedef struct {
    MwDrivingBackend *backend; /* borrowed at its final stable address */
    MwVehicleBodySpec spec;
    MwWheelWorldSurface surfaces[MW_DRIVING_SESSION_SURFACES];
    size_t surface_count;
    uint32_t unknown_surface_key;
    MwDrivingSessionFrame committed,trial;
    MwDrivingSessionHooks hooks;
    MwDrivingSessionBehavior behavior;
    MwVehicleWorldActor *trial_actor; /* valid only within an admitted tick */
    bool opened,trial_active,physics_finished,body_integrated,batch_bound,behavior_dispatch;
} MwDrivingSession;
/* Install/remove only outside a trial. NULL removes an existing owner. */
bool mw_driving_session_behavior(MwDrivingSession *,const MwDrivingSessionBehavior *);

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
/* Stable-address staged source tick, for the original multi-body scheduler.
   All begin_integrate calls precede pair processing; all end_body calls precede
   any physics call. Do not use these while backend_advance is active. */
typedef struct {
    MwDrivingSession *session;
    MwVehicleRuntimeState state;
    MwVehicleWorldActor actor;
    MwOriginalRigidBody previous;
    MwVehicleRuntimeInput input;
    MwVehicleRuntimeOutput output;
    unsigned phase;
} MwDrivingSessionTick;
bool mw_driving_session_tick_begin_integrate(MwDrivingSessionTick *,MwDrivingSession *,
    const MwVehicleRuntimeInput *);
bool mw_driving_session_tick_end_body(MwDrivingSessionTick *);
bool mw_driving_session_tick_physics(MwDrivingSessionTick *);
/* Commit cannot fail after phase3. Does not advance backend scheduler debt;
   batch owner advances the shared clock/debt after all participants succeed. */
void mw_driving_session_tick_commit(MwDrivingSessionTick *);
void mw_driving_session_tick_abort(MwDrivingSessionTick *);
#endif
