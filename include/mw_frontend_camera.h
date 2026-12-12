#ifndef MW_FRONTEND_CAMERA_H
#define MW_FRONTEND_CAMERA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Original SelectCarCameraData order: vertical/horizontal degrees, radius,
 * roll degrees, FOV degrees, look-at XYZ in original source coordinates. */
typedef struct {
    float data[8], seconds, damping;
    int32_t periods;
    uint32_t key;
} MwFrontendCameraRecord;
typedef struct { const unsigned char *data; size_t bytes; } MwFrontendCameraPack;
typedef struct {
    float current[8], start[8], goal[8];
    float elapsed, duration, damping;
    int32_t periods;
    uint32_t mode;
    bool initialized;
} MwFrontendCamera;
/* Source-bound converted attributes. Borrowed storage; no allocation or I/O.
 * Rejected operations preserve their output/state. */
bool mw_frontend_camera_open(MwFrontendCameraPack *,const void *,size_t);
bool mw_frontend_camera_record(const MwFrontendCameraPack *,const char *,MwFrontendCameraRecord *);
bool mw_frontend_camera_start(MwFrontendCamera *,const MwFrontendCameraRecord *);
bool mw_frontend_camera_desire(MwFrontendCamera *,const MwFrontendCameraRecord *);
/* Original automatic orientation animation (ControlMode 0/2). User orbit,
 * screen selection and automatic idle rotation are separate consumers. */
bool mw_frontend_camera_step(MwFrontendCamera *,float seconds);
#endif
