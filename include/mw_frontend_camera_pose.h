#ifndef MW_FRONTEND_CAMERA_POSE_H
#define MW_FRONTEND_CAMERA_POSE_H
#include <stdbool.h>
/* Original source XYZ, not viewer XYZ. data: vertical/horizontal degrees,
 * radius, bank degrees, FOV degrees, look-at XYZ. Failure preserves outputs. */
bool mw_frontend_camera_pose(const float data[8],float eye[3],float target[3],float up[3]);
#endif
