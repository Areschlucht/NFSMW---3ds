#ifndef MW_DRIVING_APP_H
#define MW_DRIVING_APP_H
#include "mw_driving_world.h"
#include "mw_event_catalog.h"

typedef struct MwDrivingApp MwDrivingApp;
typedef enum { MW_DRIVING_APP_OK=0,MW_DRIVING_APP_INVALID=-1,
    MW_DRIVING_APP_IO=-2,MW_DRIVING_APP_ASSET=-3,MW_DRIVING_APP_WORLD=-4,
    MW_DRIVING_APP_BUDGET=-5,MW_DRIVING_APP_UNSUPPORTED=-6 } MwDrivingAppStatus;
typedef struct {
    const char *asset_root; /* exact staged ROOT, containing physics/ */
    const char *profile,*bounds; /* admitted roster/preset physical & BND names */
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
} MwDrivingAppConfig;
typedef struct {
    MwDrivingView motion;
    float render_matrix_original[16],model_offset[3];
    float wheel_angular_speed[4],wheel_compression[4];
    float signed_speed,absolute_speed,rpm,source_time,steering_turns;
    unsigned gear_slot,contacts;
    uint64_t ticks,collision_events;
    MwDrivingWorldStats world;
} MwDrivingAppView;

/* Loading-only: owns exact staged source sidecars/BND, copied source grid,
   surfaces and physics session. Uses existing port assets, not another demo.
   Missing/mismatched profiles reject. Asset/config strings are copied.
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
const char *mw_driving_app_error(const MwDrivingApp *);
/* Current implementation admits the single source player/static-world domain.
   Moving pairs require source batch SimStart before ANY vehicle Physics task;
   visual NPCs are not treated as admitted physical bodies by this adapter. */
#endif
