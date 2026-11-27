#ifndef MW_DRIVING_BATCH_H
#define MW_DRIVING_BATCH_H
#include "mw_driving_world.h"
#include "mw_body_object_grid.h"
typedef struct MwDrivingBatch MwDrivingBatch;
typedef struct {
    MwDrivingSession *session;
    MwDrivingWorld *world;
    uint8_t constructor_rank; /* actual unique constructor call order0..count-1 */
    float constructor_position[3],constructor_radius;
    uint8_t source_index; /* actual64-slot source Volatile registration index */
    /* Actual class/owner getters and reaction attributes. Body/spec pointers
       are rebound to this session's trial. Metadata is not inferred from art. */
    MwBodyObjectOwner owner;
    MwBodyObjectVehiclePolicy vehicle;
    bool attribute_1f989f01_present,attribute_1f989f01;
} MwDrivingBatchActor;
typedef struct {
    /* Complete actual source RigidBody list order, independently of source_index.
       Stable actors/session/world addresses until close. No visual NPC list. */
    const MwDrivingBatchActor *actors;
    size_t count,event_capacity,pair_event_capacity;
    /* Required genuine game event/effect owner. Called after ALL bodies,
       pairs, OnEnd and Physics commit. Player numerical listener already ran;
       this consumes actual damage/audio/story/attachment effects in queue order.
       Do not close/reenter batch from this callback. */
    void (*publish)(void *,const MwBodyObjectResolved *,size_t,
        const MwVehicleRuntimeOutput *,size_t,float source_time);
    void *context;
} MwDrivingBatchConfig;
typedef struct {
    MwDrivingStatus status;
    unsigned completed_ticks;
    double remaining_seconds;
    size_t pairs,events;
} MwDrivingBatchAdvance;
/* Owns trial bodies, original RBGrid history and ordered global event queue.
   No allocation/fileIO during ticks. Session world's individual publishers are
   deferred until close; batch publishes the shared queue instead. */
bool mw_driving_batch_open(MwDrivingBatch **,const MwDrivingBatchConfig *);
void mw_driving_batch_close(MwDrivingBatch *);
MwDrivingBatchAdvance mw_driving_batch_advance(MwDrivingBatch *,
    const MwVehicleRuntimeInput *inputs,size_t count,float elapsed,unsigned maximum_ticks);
/* Actual owner gameplay state (invulnerability/detach/animation/reactions) may
   be updated outside an advance. Preserves numerical last_penetration history.
   Changing body/spec, identity, source index or registered membership requires
   a source registration operation, not mutating this pointer. */
/* Exact SetGoal reaction-selection sub-operation, not the complete AI goal
   lifecycle. Caller supplies actual old/new goals and AI attribute bindings;
   selected nonzero key requires its matching source NRX. Atomic on failure. */
int mw_driving_batch_goal_reactions(MwDrivingBatch *,size_t,
    const MwBodyObjectReactionBindings *,uint32_t old_goal,uint32_t new_goal,
    const MwBodyObjectReactions *selected);
MwBodyObjectVehiclePolicy *mw_driving_batch_vehicle(MwDrivingBatch *,size_t);
MwBodyObjectOwner *mw_driving_batch_owner(MwDrivingBatch *,size_t);
#endif
