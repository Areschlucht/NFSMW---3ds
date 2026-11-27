#ifndef MW_BODY_GROUND2D_H
#define MW_BODY_GROUND2D_H
#include "mw_body_world.h"
#include "mw_wheel_world.h"
enum { MW_BODY_GROUND2D_CONTACTS=16,MW_BODY_GROUND2D_MESH_VERTICES=16 };
typedef struct {
    const float (*vertices)[4];size_t count;
    uint32_t material_key;
    uint16_t flags; /* original runtime Mesh flags, bit0 excludes this mesh */
} MwBodyGroundMesh;
typedef struct {
    const MwBodyCollisionShape *primitives;size_t primitive_count;
    const MwBodyGroundMesh *meshes;size_t mesh_count;
    /* Source body dimension and owner WWorldPos/ground plane, not mesh bounds.
       The original copies WWorldPos locally; this input stays unchanged. */
    float dimension[3],ground_plane[4];
    MwWheelWorldPosition owner_position;
    const MwWheelWorldTriangle *triangles;size_t triangle_count;
    uint32_t unknown_surface_key;
    float seconds;
    bool original_geometry_order,original_cache_order;
} MwBodyGround2dInput;
typedef struct {
    MwBodyGroundPacket packets[MW_BODY_GROUND2D_CONTACTS];
    float correction_normal[3],correction_distance;
    MwWheelWorldPosition last_query_position;
    float last_query_plane[4];
    unsigned count,queries;
} MwBodyGround2dProduced;
enum { MW_BODY_GROUND_GEOMETRY_PRIMITIVES=32,MW_BODY_GROUND_GEOMETRY_MESHES=16 };
typedef struct {
    MwBodyCollisionShape primitives[MW_BODY_GROUND_GEOMETRY_PRIMITIVES];
    MwBodyGroundMesh meshes[MW_BODY_GROUND_GEOMETRY_MESHES];
    float vertices[MW_BODY_GROUND_GEOMETRY_MESHES][MW_BODY_GROUND2D_MESH_VERTICES][4];
    uint32_t mesh_tokens[MW_BODY_GROUND_GEOMETRY_MESHES],model_key;
    unsigned primitive_count,mesh_count;
    float primitive_radius; /* original full PrimitiveList radius */
} MwBodyGroundGeometry;
/* Owns original numeric detailed-child geometry. Preserves constructor list
   order (spheres prepend, boxes append; meshes append), all primitive flags,
   actual BND vertices/material identities and the full collider radius.
   No render bounds or root-only surrogate. Returns0 success, negative input/
   unsupported/budget. Material lookup is a pure complete source catalogue.
   Keep final address stable: mesh views point into this object's vertices. */
int mw_body_ground_geometry_open(MwBodyGroundGeometry *,const void *bounds,size_t,
    uint32_t model_key,const float collision_box_pad[3],
    bool (*material)(void *,uint32_t,uint32_t *,float *),void *);
/* Original DoInstanceCollision2d802360B8 packet construction, descending
   source small-list sort and correction producer. Uses actual source-ordered
   triangle queries; unavailable world/geometry must reject, never flatten.
   Packet geometry includes original quaternion/pad/mesh vertices. Source
   ordered primitive and mesh lists are separate; a wall-only actor list is
   insufficient. Output is transactional. API mesh budget is16vertices. */
bool mw_body_ground2d_produce(const MwOriginalRigidBody *,const MwBodyGround2dInput *,
    MwBodyGround2dProduced *);
/* Actual SimSurface lookup boundary. Implement source unknown-collection
   fallback for missing keys; returning false rejects the complete phase. */
typedef bool (*MwBodyGroundSurface)(void *,uint32_t requested,uint32_t *resolved,
    float *ground_friction);
/* Complete numeric 2D constraint phase: produce, resolve in source order,
   then original independent maximum-penetration position correction. count is
   actual leversInContact; original body ground-plane and owner WWorldPos remain
   unchanged. Does not implement the distinct 3D/OBB/dynamic collision phases. */
bool mw_body_ground2d_step(MwOriginalRigidBody *,float mass,const MwVehicleBodySpec *,
    const MwBodyGround2dInput *,MwBodyGroundSurface,void *,uint32_t entity,
    MwBodyGround2dProduced *,MwBodyGroundResult *);
#endif
