#ifndef MW_VEHICLE_INITIALIZATION_H
#define MW_VEHICLE_INITIALIZATION_H
#include "mw_original_rigid_body.h"
/* All positions/directions use the original native Y-up coordinates. Values
   below are physical source parameters, never render-model bounds. */
typedef struct {
    MwOriginalRigidBodyParameters physical;
    float local_cg[3],drag[3],angular_drag[3];
    float position[3],velocity[3],angular_velocity[3],matrix[16];
    uint32_t simable_type;
    bool active;
} MwVehicleBodyConstruction;
typedef struct {
    float dimension[3],radius,ground_normal[4];
    uint16_t status_previous;
    uint8_t levers_in_contact;
} MwVehicleBodyInitialization;
/* Numeric body construction from RigidBody80232794/RBVehicle8023BA58.
   Allocator slots, collider/geometry registration and COM interfaces belong to
   the caller. They are not synthesized by this numeric-state operation. */
bool mw_vehicle_body_construct(const MwVehicleBodyConstruction *,
    MwOriginalRigidBody *,MwVehicleBodyInitialization *);
/* PlaceObject802346C8: wake/reset dynamics and change pose. This is distinct
   from RigidBody::Reset802337B8, which only clears/updates the collider. */
bool mw_vehicle_body_place(MwOriginalRigidBody *,MwVehicleBodyInitialization *,
    uint32_t simable_type,const float matrix[16],const float position[3]);
/* Util_GenerateMatrix80278A30. NULL up requests the source (0,1,0) vector. */
bool mw_vehicle_spawn_matrix(const float forward[3],const float *up,float matrix[16]);
/* VehicleRenderConn::OnLoaded802D21DC: original BND ROOT extra signed shorts
   at root+24, in millimetres. These are distinct from the root center+8.
   The result uses the original renderer's (z,-x,y) coordinate convention. */
bool mw_vehicle_model_offset(const int16_t root_extra_mm[3],float offset[3]);
/* bConvertFromBond8005D548, then BuildRenderMatrix802D645C numeric pose.
   Input is the original body GetMatrix4 with position in lanes12..14;
   output is the original render-model transform. No art-ground correction
   or visual bounding-box normalization is applied. All outputs are atomic;
   input/output matrices may alias. Renderer interpolation/velocity records
   preceding the pose-copy window are outside this operation. */
bool mw_vehicle_render_matrix(const float body_matrix_native[16],
    const float model_offset[3],float render_matrix[16]);
typedef struct {
    float position[3],forward[3],halfextent_y,gravity,mass;
    bool has_suspension;
    float wheel_local[4][3];
    float spring_stiffness_lb_inches[2],ride_height_inches[2];
    /* Actual optional IVehicle::GetTunings field+0C, in source inches. The
       original fmaf(tuning,0.0254,base) is preserved, rather than adding an
       independently rounded metre offset. */
    float tuning_ride_height_inches;
    bool tunings_present;
} MwVehicleGroundPlacementInput;
typedef struct {
    /* First rigorous center query: original mask0/type3. Four subsequent face
       queries: WWorldPos::FindClosestFace(point,true), source wheel order0..3.
       Return false for execution failure; hit=false is a normal source miss. */
    bool (*height)(void *,const float point[3],bool rigorous,bool prefer_road,
        bool *hit,float *height);
    void *context;
} MwVehicleGroundPlacementHooks;
typedef struct {
    float position[3],matrix[16],wheel_query[4][3],compression[4];
    bool grounded,center_hit,wheel_hit[4];
    unsigned query_count;
} MwVehicleGroundPlacement;
/* Numeric source SetVehicleOnGround80213900 pose. Misses retain the supplied
   source position and level heading, exactly as the source path does. Does not
   substitute a flat ground, visual offset, or fabricated wheel contact. Actual
   body PlaceObject, behavior resets and real Wheel::InitPosition follow this. */
bool mw_vehicle_ground_placement(const MwVehicleGroundPlacementInput *,
    const MwVehicleGroundPlacementHooks *,MwVehicleGroundPlacement *);
#endif
