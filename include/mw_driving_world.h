#ifndef MW_DRIVING_WORLD_H
#define MW_DRIVING_WORLD_H
#include "mw_driving_session.h"
#include "mw_body_world.h"
#include "mw_body_ground2d.h"
#include "mw_world_state.h"

typedef struct {
    MwWheelWorldSurface wheel;
    float world_friction,ground_friction;
} MwDrivingWorldSurface;
/* NDS1 source-bound complete SimSurface catalogue. No grip/friction aliases.
   Unknown keys resolve to its actual unknown collection. */
int mw_driving_world_surfaces_open(const void *,size_t,MwDrivingWorldSurface *,
    size_t capacity,size_t *count,uint32_t *unknown_key);

typedef struct MwDrivingWorld MwDrivingWorld;
typedef enum {
    MW_DRIVING_WORLD_OK=0,MW_DRIVING_WORLD_INVALID=-1,
    MW_DRIVING_WORLD_BUDGET=-2,MW_DRIVING_WORLD_NOT_READY=-3,
    MW_DRIVING_WORLD_UNSUPPORTED=-4
} MwDrivingWorldStatus;
/* Portable memory budgets, not original engine limits. Allocated during open;
   callbacks perform no allocation or file I/O. */
typedef struct {size_t instances,cached_instances,barriers,triangles,events;} MwDrivingWorldLimits;
typedef struct {
    WorldCollisionRuntime *collision;
    const MwWorldState *activation; /* required when collision groups are bound */
    MwDrivingBytes grid,surfaces;
    MwDrivingBackend *backend; /* loaded source BND/profile, final stable address */
    MwVehicleBodySpec spec;
    MwDrivingWorldLimits limits;
    uint32_t entity_id;
    /* Actual registered WGrid managed dynamic collision instances/OBB objects.
       Moving cars register with separate RBGrid, not this WGrid list.
       Current static provider refuses nonzero counts rather than omit pairs. */
    size_t dynamic_objects;
    /* Required event/effect consumer. Called only after the whole numerical
       tick commits; events retain original ordering and numerical fields.
       The game's event task/owner routing remains the consumer's responsibility. */
    void (*publish)(void *,const MwBodyWorldEvent *,size_t,
        const MwVehicleRuntimeState *,const MwVehicleRuntimeOutput *);
    void *publish_context;
    /* Caller keeps the immutable grid alive until world_close. */
    bool borrow_grid;
} MwDrivingWorldConfig;
typedef struct {
    MwDrivingWorldStatus status;
    uint64_t ticks,cache_rebuilds,wall_contacts,ground_contacts,events;
    size_t instances,cached_instances,barriers,triangles;
    float collider_radius,ground_plane[4];
    unsigned body_contacts;
} MwDrivingWorldStats;

/* Owns copied static grid, complete surfaces, numeric BND ground geometry and
   two cache banks. Borrowed collision activation must remain stable through a
   tick. Source static category2 OBB candidates / registered dynamic objects,
   emulated bodies and unsupported 3D instance branches are explicit refusals.
   Zero-initialize *out; close releases only this provider's owned memory. */
int mw_driving_world_open(MwDrivingWorld **out,const MwDrivingWorldConfig *);
void mw_driving_world_close(MwDrivingWorld *);
/* Loading/admission phase after actual collision/group activation. Re-enumerates
   source instances and invalidates collider caches. Never called from a tick. */
int mw_driving_world_refresh(MwDrivingWorld *);
/* Source terrain queries for original SetVehicleOnGround. Resets only its
   temporary spawn WWorldPos; does not move the actor or flatten a miss. */
/* Actual global source query; loading/NIS phase, outside a driving trial. */
bool mw_driving_world_height(MwDrivingWorld *,const float point_native[3],bool rigorous,bool *hit,float *height);
/* Read-only committed source WCollider triangle list, in original cache order.
   Borrow only until the next physics advance, activation refresh or close.
   Presentation queries own their separate WWorldPos state; never mutate the
   wheel/body positions through this view. No allocation, I/O or cache rebuild. */
typedef struct {const MwWheelWorldTriangle *triangles;size_t count;} MwDrivingTerrainView;
bool mw_driving_world_terrain(const MwDrivingWorld *,MwDrivingTerrainView *);
/* MwPursuitWorldRay-compatible source mode3 query, outside a numerical trial.
   Revalidates actual activation on EVERY call and uses this world's original
   grid/lookup/scratch. No allocation/I/O. False leaves actual_hit untouched.
   Only the current static identity collision domain is supported. */
bool mw_driving_world_pursuit_ray(void *,const float from_native[4],
    const float to_native[4],unsigned mode,bool *actual_hit);
bool mw_driving_world_placement_with_height(MwDrivingWorld *,float physical_halfheight,MwVehicleGroundPlacementHooks *);
bool mw_driving_world_placement_hooks(MwDrivingWorld *,MwVehicleGroundPlacementHooks *);
/* Seed actual owner/WWorldPos and four source Wheel::InitPosition queries from
   the backend's source-constructed/placed body. Requires backend.start first.
   Caller supplies original body initialization and source owner construction. */
int mw_driving_world_seed(MwDrivingWorld *,const MwVehicleBodyInitialization *,
    const MwVehicleSourceContext *,MwDrivingSessionFrame *);
bool mw_driving_world_hooks(MwDrivingWorld *,MwDrivingSessionHooks *);
bool mw_driving_world_stats(const MwDrivingWorld *,MwDrivingWorldStats *);
/* Read-only original event queue while a transaction is active. Borrowed until
   commit/abort; consumers stage effects and publish only after commit. */
const MwBodyGroundGeometry *mw_driving_world_body_geometry(const MwDrivingWorld *);
/* Batch owner takes over the shared source event drain. Toggle only outside
   a trial; suppresses per-world publish, never discards the copied queue. */
bool mw_driving_world_defer_publication(MwDrivingWorld *,bool);
bool mw_driving_world_trial_events(const MwDrivingWorld *,const MwBodyWorldEvent **,size_t *);
#endif
