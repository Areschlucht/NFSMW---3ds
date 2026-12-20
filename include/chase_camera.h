#ifndef CHASE_CAMERA_H
#define CHASE_CAMERA_H
#include "driving_controller.h"
#include "mw_chase_source.h"
#include "mw_drive_camera.h"
typedef struct {
    uint32_t world_timer;
    float top_speed,collision_damping,drift,camera_scale;
    bool touching_ground,under_vehicle,nos_engaged,gear_changing,look_back;
    float dutch[3];
} ChaseSourceProviders;
typedef struct {
    MwOriginalCameraCubic eye[3],look[3],fov;
    bool initialized;
} ChaseSourcePlacement;
typedef struct {
    float eye[3],target[3],velocity[3],target_velocity[3],heading,fov;
    bool initialized,source_bound;
    MwChaseSourceConfig source;
    MwChaseSourceMotion source_motion;
    ChaseSourcePlacement source_placement;
    MwDriveCamera source_driver;
    MwDriveCameraAnchor source_anchor;
    float source_view[16],up[3];
    uint16_t source_lens_table[257];
    double source_adapter_time;
} ChaseCamera;
bool chase_reset(ChaseCamera *camera,const DriveState *car,float height);
bool chase_step(ChaseCamera *camera,const DriveState *car,float height,float seconds);
/* Call after reset and after changing active car. Reset deliberately clears
   bindings, preserving safety for existing callers with uninitialized storage.
   This activates source Anchor/acceleration, direction, authored tuning,
   eye/look/up/FOV channels, speed hugging, timer/impact/gear placement and lens.
   Live owner/world query inputs, transitions, collision and noise remain gates. */
enum { CHASE_BUMPER, CHASE_HOOD, CHASE_CLOSE, CHASE_FAR };
bool chase_cycle_view(ChaseCamera *,const MwChaseAsset *);
bool chase_bind_source(ChaseCamera *,const MwChaseAsset *,uint32_t ecar,unsigned mode,int original_view_state);
/* Explicit original WorldConn frame: matrix basis is forward/left/up/position,
   each four floats; world axes are X/Y horizontal,Z up. Velocity uses those
   world axes. viewer_origin is in viewer XYZ; output conversion is(X,Z,-Y).
   This avoids reconstructing the actual body from planar yaw/speed. */
bool chase_step_source(ChaseCamera *,const float world_matrix[16],
    const float world_velocity[3],const float viewer_origin[3],float seconds);
/* WorldBodyConn80309744..80309780 converts actual native body/velocity with
   bConvertFromBond and(Z,-X,Y), without the render-model BND offset. */
bool chase_step_source_body(ChaseCamera *,const float native_matrix[16],
    const float native_velocity[3],const float viewer_origin[3],float seconds);
/* Live original-provider path. Caller supplies WorldTimer and real query/owner
   flags; zeros are explicit inputs, never proof those producers are closed. */
bool chase_step_source_body_live(ChaseCamera *,const float native_matrix[16],
    const float native_velocity[3],const float viewer_origin[3],float seconds,
    const ChaseSourceProviders *);
#endif
