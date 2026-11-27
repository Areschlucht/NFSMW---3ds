#ifndef MW_BODY_OBJECT_COLLISION_H
#define MW_BODY_OBJECT_COLLISION_H
#include "mw_body_world.h"
#include "mw_vehicle_world.h"
#include "mw_body_ground2d.h"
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
/* Source IEntity immobility and base RigidBody.ModifyCollision802369B8.
   detach_force is owner mDetachForce, not brake-pedal input. RBVehicle adds
   its distinct class-specific policy after this base stage. */
bool mw_body_object_is_immobile(const MwOriginalRigidBody *,const MwVehicleBodySpec *);
bool mw_body_object_modify_base(MwBodyObjectMoment *,const MwOriginalRigidBody *,
 const MwVehicleBodySpec *,float source_detach_force,bool other_source_immobile);
typedef struct {
 float elasticity,roll_height,weight_bias,mass_scale,stun_speed,stun_time;
} MwBodyObjectReaction;
typedef struct {uint32_t collection_key;MwBodyObjectReaction reactions[4];} MwBodyObjectReactions;
/* Own NRX1 package exported from exact source collisionreactions layout. */
bool mw_body_object_reactions_open(MwBodyObjectReactions *,const void *,size_t);
enum {MW_BODY_OBJECT_REACTION_GOALS=8};
typedef struct {uint32_t goal_key,reaction_key;} MwBodyObjectReactionGoal;
typedef struct {
 uint32_t ai_collection_key,default_reaction_key,count;
 bool default_present;
 MwBodyObjectReactionGoal goals[MW_BODY_OBJECT_REACTION_GOALS];
} MwBodyObjectReactionBindings;
bool mw_body_object_reaction_bindings_open(MwBodyObjectReactionBindings *,const void *,size_t);
/* Actual AIVehicle.SetGoal8001D704 selection: no update on unchanged goal or
   driver outside1..3; first matching goal wins, else actual fallback RefSpec.
   Returns1 replace/clear original reactions (key0 clears),0 no owner update,
   negative malformed. Caller must load the selected real NRX before publish. */
int mw_body_object_select_reactions(const MwBodyObjectReactionBindings *,
 uint32_t old_goal,uint32_t new_goal,uint32_t driver_class,uint32_t *reaction_key);
typedef struct {
 /* Actual owner/interface values, never inferred from visible actor kind. */
 bool is_animating,is_player,suspension_present,other_suspension_present;
 uint32_t wheels_on_ground,other_wheels_on_ground,other_simable_type;
 bool player_reactions_present,other_vehicle_present;
 uint32_t other_driver_class;
 /* Source Attrib instance lookup of key1F989F01 for a type2 owner. */
 bool other_attribute_1f989f01_present,other_attribute_1f989f01;
 float forward[3],collision_cg[3],collision_mass;
 /* Original layout order: rear-side, front-side, front, rear. */
 MwBodyObjectReaction reactions[4];
} MwBodyObjectVehiclePolicy;
/* Complete RBVehicle.ModifyCollision8023C6A4 with its base stage. Required
   interface/Attrib ownership inputs above must come from the actual owner. */
bool mw_body_object_modify_vehicle(MwBodyObjectMoment *,const MwOriginalRigidBody *,
 const MwVehicleBodySpec *,float source_detach_force,bool other_source_immobile,
 const MwBodyObjectPlane *,const MwBodyObjectVehiclePolicy *);
/* Full original Geometry::FindIntersection dispatcher for source shape0,
   box1 and sphere2. Includes both input orientations and sphere/sphere;
   out may alias either input. Misses retain original dispatcher field writes.
   Unsupported/malformed inputs reject transactionally with -1. */
int mw_body_object_intersection(const MwVehicleWorldGeometry *,
 const MwVehicleWorldGeometry *,MwVehicleWorldGeometry *);
typedef struct {
 MwBodyWorldEvent event;
 bool separated,reacted,detached_a,detached_b;
} MwBodyObjectResolved;
/* Original ResolveObjectCollision80237044..80237748 numeric tail, AFTER
   both actual class ModifyCollision calls. Final modified moments are explicit
   inputs; calling only the base modifier for an RBVehicle is insufficient.
   Updates both bodies and returns source response0/1 or negative malformed.
   The source ECollision queue/attachment notification owner must consume the
   returned event and detach flags in its real update phase. */
int mw_body_object_resolve_modified(MwOriginalRigidBody *a,float actual_mass_a,
 uint32_t simable_type_a,const MwBodyObjectMoment *modified_a,uint32_t entity_a,
 uint32_t primitive_surface_a,MwOriginalRigidBody *b,float actual_mass_b,
 uint32_t simable_type_b,const MwBodyObjectMoment *modified_b,uint32_t entity_b,
 uint32_t primitive_surface_b,const MwBodyObjectPlane *,float source_penetration,
 bool source_penetrates_other,MwBodyObjectResolved *);
enum { MW_BODY_OBJECT_BASE=0,MW_BODY_OBJECT_VEHICLE=1 };
typedef struct {
 MwOriginalRigidBody *body;
 const MwVehicleBodySpec *spec;
 const MwBodyObjectVehiclePolicy *vehicle_policy;
 float mass,detach_force,last_penetration;
 uint32_t simable_type,entity_id,invulnerable_state,body_class;
 bool object_collisions_enabled; /* actual RBVehicle mObjectCollisionsEnabled */
} MwBodyObjectOwner;
/* Complete numerical source ResolveObjectCollision, including both actual
   DoPenetration policies, constructor, friction/elasticity, class modifiers,
   separation and shared response/event. Source frame_time is Sim::Time().
   BASE and VEHICLE (also the proved RBCop forwarding wrapper) must
   identify the actual source vtable policy; other classes
   require their real override. Caller owns ECollision queue/consumer dispatch.
   Primitive traversal/admission remains the separate OnObjectOverlap phase. */
int mw_body_object_resolve(MwBodyObjectOwner *,MwBodyObjectOwner *,
 const float normal[3],const float point[3],float source_penetration,
 bool source_penetrates_other,uint32_t primitive_surface_a,
 uint32_t primitive_surface_b,float source_frame_time,MwBodyObjectResolved *);
typedef struct {
 const MwBodyGroundGeometry *geometry;
 float previous_position[MW_BODY_GROUND_GEOMETRY_PRIMITIVES][3];
 bool prepared;
} MwBodyObjectActor;
typedef struct {unsigned tested_pairs,contacts,events;} MwBodyObjectOverlapResult;
/* Full source child list retained by ground geometry (not wall-filtered list).
   Bind does not synthesize or replace geometry. Prepare must run for EVERY
   owner before its original SimStart integration phase. */
bool mw_body_object_actor_bind(MwBodyObjectActor *,const MwBodyGroundGeometry *);
bool mw_body_object_actor_prepare(MwBodyObjectActor *,const MwOriginalRigidBody *);
/* Original OnObjectOverlap802380F4: real radius test, both class admission
   policies, source primitive flag/order, SetCollision timing/alias retention,
   then shared source response. Uses BASE/RBVehicle policies only; Smackable's
   separate articulation suppression must be owned before admitting that class.
   Caller event scratch needs activePrimitiveA*activePrimitiveB capacity; entries
   are published only via result.events on success, scratch unspecified on error.
   Both bodies/last-penetration fields are transactional. Grid pair traversal,
   all-owner SimStart batching and ECollision consumers remain caller-owned. */
int mw_body_object_overlap(MwBodyObjectOwner *,const MwBodyObjectActor *,
 MwBodyObjectOwner *,const MwBodyObjectActor *,float source_frame_time,
 MwBodyObjectResolved *event_scratch,size_t event_capacity,MwBodyObjectOverlapResult *);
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
