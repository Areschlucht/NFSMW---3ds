#ifndef MW_CAMERA_TRANSITION_H
#define MW_CAMERA_TRANSITION_H
#include "mw_original_camera_cubic.h"
#include "mw_drive_camera.h"
/* EyeCubicInit80067DC8 / LookCubicInit80067EEC numerical body. Inputs are
   actual prior CameraAI camera position/velocity in the original world frame.
   Optional matrix is the original caller's world-to-new-camera-space matrix;
   optional anchor_velocity is subtracted before duration scaling.
   Preserves targets/curve state and rejects invalid output transactionally.
   This does not select a previous camera or decide the constructor's snap gate. */
bool mw_camera_transition_channels(MwOriginalCameraCubic channels[3],
    const float previous_position[3],const float previous_velocity[3],
    const float world_to_space[16],const float anchor_velocity[3]);
/* FovCubicInit80067D1C. Both prior scalar fields are original uint16 turns. */
bool mw_camera_transition_fov(MwOriginalCameraCubic *,uint16_t prior_fov,uint16_t prior_fov_velocity);
/* Final constructor gate800726D4..80072878, after desired targets and previous
   channel values have been populated. Caller owns normal constructor clearing
   of impact/bookkeeping fields. This changes eye/look/up/fov channels on snap,
   or sets ignore_snap_seconds=1 on accepted continuity; forward is untouched. */
bool mw_camera_transition_finish(MwDriveCamera *,bool has_previous,bool *continuity);
#endif
