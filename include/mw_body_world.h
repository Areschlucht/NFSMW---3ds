#ifndef MW_BODY_WORLD_H
#define MW_BODY_WORLD_H
#include "mw_vehicle_world.h"
#include "mw_vehicle_body_spec.h"
/* Source RigidBody::OnBeginFrame split around original integration. The
   before part only sets source flags0x400. The after part clears previous
   force/torque and seeds NEXT interval's gravity for state0 unless flags2.
   Keep previous_flags as the actual Volatile::statusPrev field, not state. */
/* PVehicle::LoadBehaviors80212E4C..80212FE0 actual RBComplexParams
   fCollisionMask producer from source DriverClass (human0/racer3/remote6:0,
   cop2:0x80, remaining classes:0x40). No interface or mode inference. */
uint32_t mw_body_world_collision_mask(uint32_t source_driver_class);
bool mw_body_world_begin(MwOriginalRigidBody *);
bool mw_body_world_after_integration(MwOriginalRigidBody *,float source_mass,
    const MwVehicleBodySpec *,uint16_t *previous_flags);
/* Portable counterpart of source Sim::Collision::Info. Native identities
   are explicit entity/surface keys rather than original process pointers. */
typedef struct {
    float position[3];uint32_t object_a_surface;
    float normal[3];uint32_t type_flags;
    float closing_velocity[3],force,arm_a[3];uint32_t object_a;
    float arm_b[3];uint32_t object_b;
    float object_a_velocity[3],impulse_a,object_b_velocity[3],impulse_b;
    float sliding_velocity[3];uint32_t object_b_surface;
} MwBodyWorldEvent;
/* Source OnWCollide80238420 + ResolveWorldCollision80237CA4, static wall
   branch. Requires actual resolved SimSurface.WORLD_FRICTION. Player modifier
   reads the actual forward getter supplied by the owning vehicle. force>0
   produces one event; caller owns actual event dispatch and cannot silently
   substitute a ground/body material coefficient. Return1 event,0 no event,
   -1 invalid. Position correction and flags4 happen for all valid contacts. */
int mw_body_world_wall(MwOriginalRigidBody *,float source_mass,
    const MwVehicleBodySpec *,bool is_player,const float forward[3],
    const MwVehicleWorldContact *,float surface_world_friction,
    uint32_t entity_id,uint32_t primitive_surface_key,MwBodyWorldEvent *);
/* Original CollisionPacket, 48-byte numerical layout. lever is the original
   world-space offset from body position; arm is the producer's local arm.
   penetration is carried unchanged: ResolveGroundCollision does not correct
   position. Resolved GROUND_FRICTION remains an explicit surface input. */
typedef struct {
    float lever[3];uint32_t body_surface;
    float normal[3],penetration,arm[3];uint32_t surface;
} MwBodyGroundPacket;
typedef struct {
    MwBodyGroundPacket packet;
    float surface_ground_friction;
} MwBodyGroundContact;
typedef struct {
    MwBodyWorldEvent event;
    size_t selected_packet; /* SIZE_MAX when all source packets separate */
} MwBodyGroundResult;
/* Full numeric ResolveGroundCollision80235AA8. Packets must be actual source
   producer order. First reacting packet wins, rather than summing independent
   impulses. Return1 reaction/event,0 none,-1 invalid; transactional on error.
   No packet construction, primitive admission, penetration translation, OBB
   response or dynamic-body collision is supplied by this helper. */
int mw_body_world_ground(MwOriginalRigidBody *,float source_mass,
    const MwVehicleBodySpec *,const MwBodyGroundContact *,size_t count,
    uint32_t entity_id,MwBodyGroundResult *);
#endif
