#ifndef MW_BODY_OBJECT_COLLISION_H
#define MW_BODY_OBJECT_COLLISION_H
#include "mw_body_world.h"
#include "mw_vehicle_world.h"
/* Original 276-byte Dynamics::Collision::Moment numerical layout. All fields
   are scalars/vectors; no original executable or process pointers are retained.
   Inertia is the actual diagonal, not reciprocal. Ownership/state getters and
   source collision modifiers remain explicit inputs to object resolution. */
typedef struct {
 float orientation[16],orientation_inverse[16],inertia[3],cg[3];
 float velocity[3],angular_velocity[3],position[3],moment_scale[3];
 uint32_t immobile;
 float braking_force,mass,inverse_mass,closing_velocity[3],sliding_velocity[3];
 float normal_impulse[3],friction_impulse[3];uint32_t friction_state;
 float elasticity;uint32_t fixed_cg;
} MwBodyObjectMoment;
typedef struct {float point[3],normal[3],friction[2];} MwBodyObjectPlane;
/* Full original dual-body React80084690; updates both moments, preserving
   source pass order, immobile/braking/CG/mass/elasticity and friction branches.
   Returns source hit0/1, negative malformed. Both outputs transactional. */
int mw_body_object_react(MwBodyObjectMoment *,MwBodyObjectMoment *,
 const MwBodyObjectPlane *,unsigned passes);
/* Numeric original Moment construction from actual IEntity numeric getters.
   immobile/braking are real source getter outputs, not guessed from visuals.
   Caller then applies the original class-specific ModifyCollision policy. */
bool mw_body_object_moment_construct(const MwOriginalRigidBody *,float source_mass,
 bool source_immobile,float source_braking_force,MwBodyObjectMoment *);
/* Full original Geometry::FindIntersection dispatcher for source shape0,
   box1 and sphere2. Includes both input orientations and sphere/sphere;
   out may alias either input. Misses retain original dispatcher field writes.
   Unsupported/malformed inputs reject transactionally with -1. */
int mw_body_object_intersection(const MwVehicleWorldGeometry *,
 const MwVehicleWorldGeometry *,MwVehicleWorldGeometry *);
/* Original Separate80236AC8. Source IEntity mass and simable type are
   explicit: type2/type2 takes velocity-weighted separation, other pairs take
   mass-weighted separation. The contact point follows the source penetration
   owner. Returns1 separated,0 source rejection,negative malformed. */
int mw_body_object_separate(MwOriginalRigidBody *a,float source_mass_a,
 uint32_t source_simable_type_a,bool source_immobile_a,
 MwOriginalRigidBody *b,float source_mass_b,uint32_t source_simable_type_b,
 bool source_immobile_b,const float normal[3],float contact_point[3],
 float source_penetration,bool source_penetrates_other);
#endif
