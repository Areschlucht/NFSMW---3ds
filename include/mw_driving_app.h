#ifndef MW_DRIVING_APP_H
#define MW_DRIVING_APP_H
#include "mw_driving_world.h"
#include "mw_event_catalog.h"
#include "mw_impact_contact.h"

typedef struct MwDrivingApp MwDrivingApp;
typedef struct {
    float source_time;
    MwStoryEngine story;
    MwPhysicsTransmissionGearEvent gear;
    bool engine_blown_event,wake_event;
} MwDrivingAppEffects;
typedef enum { MW_DRIVING_STORY_SABOTAGE=1 } MwDrivingStoryCommandType;
typedef struct {MwDrivingStoryCommandType type;float delay_seconds;} MwDrivingStoryCommand;
typedef struct {float source_time,deadline;bool applied;} MwDrivingStoryReceipt;
typedef enum { MW_DRIVING_APP_OK=0,MW_DRIVING_APP_INVALID=-1,
    MW_DRIVING_APP_IO=-2,MW_DRIVING_APP_ASSET=-3,MW_DRIVING_APP_WORLD=-4,
    MW_DRIVING_APP_BUDGET=-5,MW_DRIVING_APP_UNSUPPORTED=-6 } MwDrivingAppStatus;
/* A complete assembled source vehicle profile. Borrowed only during open;
   source identity, embedded wheel/mechanical bytes and original BND matching
   are checked by the same loaders used for staged factory profiles. */
typedef struct {
    MwDrivingBytes runtime,wheels,mechanical,body_spec,owner;
} MwDrivingAppProfile;
typedef struct {
    const char *asset_root; /* exact staged ROOT, containing physics/ */
    const char *profile,*bounds; /* both NULL: resolve validated physics/vehicle-bindings.ndb by physical_key */
    uint32_t physical_key,model_key,entity_id;
    WorldCollisionRuntime *collision;
    const MwWorldState *activation;
    float viewer_origin[3];
    MwDrivingWorldLimits limits;
    /* Optional original owner settings/tunings. NULL constructs the source
       normal human owner; supplied identities must match the selected NVR. */
    const MwVehicleSourceContext *owner;
    /* Source event phase, after original numerical player listener effects
       commit. Other damage/audio/story listeners remain the game's consumer.
       The callback may queue actions; do not close/reenter this adapter. */
    void (*events)(void *,const MwBodyWorldEvent *,size_t,float source_time);
    void *event_context;
    /* Actual committed EngineBlown/gear/wake outputs, after source Physics.
       Other game event listeners consume them at this queue-drain boundary. */
    void (*effects)(void *,const MwDrivingAppEffects *);
    void *effects_context;
    const MwDrivingAppProfile *vehicle_profile; /* NULL: staged profile files */
} MwDrivingAppConfig;
typedef struct {
    MwDrivingView motion;
    float render_matrix_original[16],model_offset[3];
    float native_velocity[3],native_angular_velocity[3];
    MwStoryEngine story;
    float maximum_speedometer; /* actual GetMaxSpeedometer, not an art speed */
    float body_radius; /* actual committed physical body construction radius */
    bool camera_grounded,nos_engaged,gear_changing;
    uint64_t engine_blown_events;
    float wheel_slip[4][2]; /* Loaded wheels only, longitudinal and lateral m/s. */
    float wheel_angular_speed[4],wheel_compression[4];
    float wheel_rotation_radians[4]; /* Visual phase accumulated per committed tick; resets on successful spawn. */
    float max_rpm,redline;
    float signed_speed,absolute_speed,rpm,engine_throttle,source_time,steering_turns,maximum_steering_degrees; /* source_time: last committed Sim::Time */
    unsigned gear_slot,contacts;
    uint64_t ticks,collision_events;
    MwDrivingWorldStats world;
} MwDrivingAppView;

/* Loading-only: owns exact staged source sidecars/BND, copied source grid,
   surfaces and physics session. Uses existing port assets, not another demo.
   Missing/mismatched profiles reject. Asset/config strings are used only while loading.
   Caller owns collision activation and must keep it at a stable address.
   Keep *out NULL until success; failure preserves it and writes error text. */
int mw_driving_app_open(MwDrivingApp **out,const MwDrivingAppConfig *,char *error,size_t);
void mw_driving_app_close(MwDrivingApp *);
/* New source actor construction/ground placement. A source gameplay node is
   (renderX,renderY,renderZ), converted to native(-renderY,renderZ,renderX).
   source_time is current Sim time BEFORE the next step; original UpdateFrame
   advances time before SimStart, so its first task sees source_time+1/60.
   A failed respawn preserves the old admitted actor/session/world caches. */
bool mw_driving_app_spawn_native(MwDrivingApp *,const float native_position[3],
    const float native_forward[3],float source_time);
bool mw_driving_app_spawn_source(MwDrivingApp *,const MwEventNode *,float source_time);
bool mw_driving_app_spawn_event(MwDrivingApp *,const MwEventCatalog *,uint32_t,float source_time);
/* Loading/admission phase after genuine world/career activation changes. */
bool mw_driving_app_refresh_world(MwDrivingApp *);
/* Native float controls feed original InputPlayer/engine/wheels. No direct
   position/yaw controller or road clamp. Retains scheduler debt on rejection. */
MwDrivingAdvance mw_driving_app_advance(MwDrivingApp *,const MwVehicleRuntimeInput *,
    float elapsed_seconds,unsigned maximum_ticks);
bool mw_driving_app_view(const MwDrivingApp *,MwDrivingAppView *);
/* Transforms ORIGINAL unnormalized render-model local vertices to viewer
   coordinates, applying actual BND.extra/model offset and source body pose.
   Existing normalized meshes must undo their export normalization first.
   Do not add the prototype's car_ground_offset to this result. */
bool mw_driving_app_model_point(const MwDrivingApp *,const float local[3],float viewer[3]);
/* Loading-phase original reset for independent NIS actor numeric state.
   Allocates temporary query ownership, leaves the admitted player untouched.
   Strict grounded reset only: NIS original-false fallback needs its separate
   tri-state body reset adapter. Does not run NIS suspension tasks. */
bool mw_driving_app_clone_reset(void *,const float position[3],const float forward[3],
    MwOriginalRigidBody *,MwVehicleBodyInitialization *);
bool mw_driving_app_clone_actor(const MwDrivingApp *,MwOriginalRigidBody *,
    MwVehicleBodyInitialization *,float model_offset[3]);
/* Shared actual global query context for another actor's original placement.
   Begin once with THAT actor's physical half-height; execute center+4wheels
   serially before beginning another placement. No allocation after first use. */
bool mw_driving_app_placement_hooks(MwDrivingApp *,float physical_halfheight,MwVehicleGroundPlacementHooks *);
bool mw_driving_app_model_offset(const MwDrivingApp *,float offset[3]);
bool mw_driving_app_ground_native(MwDrivingApp *,const float point[3],bool rigorous,bool *hit,float *height);
/* Current admitted actor's actual collider triangles. Borrow only until the
   next advance/respawn/refresh/close; independent presentation query state. */
bool mw_driving_app_terrain(const MwDrivingApp *,MwDrivingTerrainView *);
/* MwPursuitWorldRay-compatible callback using the already admitted world.
   No lazy world construction or I/O; rejects during app advance/trial and
   stale collision activation, preserving actual_hit on any failure. */
bool mw_driving_app_take_impact(MwDrivingApp *, MwImpactContact *);
bool mw_driving_app_correct_contact(MwDrivingApp *,float dx,float dz);
bool mw_driving_app_patrol_contact(MwDrivingApp *,float dx,float dz,float obstacle_x,float obstacle_z,bool yielded);
bool mw_driving_app_pursuit_ray(void *,const float from_native[4],
    const float to_native[4],unsigned mode,bool *actual_hit);
/* Loading phase transfer of scheduler ownership. Bind only newly constructed
   source actors with tick/debt0. Normal app advance/respawn then refuses;
   close the shared batch and unbind before resuming individual scheduling.
   Borrowed session/world stay at their stable addresses until unbound. */
/* Source gameplay-event phase, outside an active tick: validates/stages the
   command atomically, then writes actual EngineRacer sabotage state. Uses last
   committed Sim::Time, never wall time or the backend's NEXT task clock.
   Repeated source sabotage is a valid no-op (receipt.applied=false). */
bool mw_driving_app_story_command(MwDrivingApp *,const MwDrivingStoryCommand *,MwDrivingStoryReceipt *);
bool mw_driving_app_batch_bind(MwDrivingApp *,bool,MwDrivingSession **,MwDrivingWorld **);
const char *mw_driving_app_error(const MwDrivingApp *);
/* Individual implementation admits source human/live racer/cop against static world.
   Moving pairs require source batch SimStart before ANY vehicle Physics task;
   visual NPCs are not treated as admitted physical bodies by this adapter. */
#endif
