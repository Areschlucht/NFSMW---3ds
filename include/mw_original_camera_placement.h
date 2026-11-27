#ifndef MW_ORIGINAL_CAMERA_PLACEMENT_H
#define MW_ORIGINAL_CAMERA_PLACEMENT_H
#include "mw_original_camera_profile.h"
#include "mw_original_camera_tuning.h"
/* Original camera coordinates: X forward, Y left, Z up. The acceleration
   argument is the mover's already filtered, local acceleration (+E4/+1C).
   lag/height may be the output of CameraSpeedHug; no speed-hug guess is made. */
typedef struct { float eye[3],look[3]; } MwOriginalCameraPlacement;
/* Original scalar whole-turn sine8005CE20; cosine is sine(angle+0x4000). */
float mw_original_camera_sine(uint16_t angle);
/* Original80074B38..80074B78 and8005D1F0. The257 uint16 entries from
   original80415FE4 are an explicit little-endian source-sidecar input. */
bool mw_original_camera_fov(float channel_turns,const unsigned char table[514],uint16_t *);
/* Direction-driven MakeSpace80073260..800732D0, after identity initialization.
   Returns original forward/left/up/position basis without extra normalization. */
bool mw_original_camera_space(const float direction[3],const float position[3],float matrix[16]);
/* Ordinary SetDesired800739D0..80073B78; supports both original chase and
   fixed-body modes. All input/output vectors retain original axis order.
   Collision, tilt, acceleration producer and world transform are later stages. */
bool mw_original_camera_placement(const MwOriginalCameraProfileCache *,unsigned mode,
    const MwOriginalCameraTuning *,const float local_acceleration[3],
    float lag,float lateral,float height,MwOriginalCameraPlacement *);
#endif
