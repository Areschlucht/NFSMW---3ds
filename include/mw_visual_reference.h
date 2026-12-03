#ifndef MW_VISUAL_REFERENCE_H
#define MW_VISUAL_REFERENCE_H
#include <citro3d.h>
#include "mw_original_visual_frame.h"
/* Diagnostic connection to the real application, not the optimized renderer.
   Owns fixed frame buffers allocated at scene admission. Source profile stays
   fixed to the admitted direct look; dynamic weather is a separate producer. */
typedef struct {
    MwOriginalVisualConstants constants;
    unsigned char black[256],colour[256];
    unsigned char *transfer,*rgba,*intensity;
    bool ready;
    float milliseconds;
} MwVisualReference;
bool mw_visual_reference_open(MwVisualReference *,const char *profile_path);
/* Profile/response admission only; no CPU frame buffers for the GPU path. */
bool mw_visual_reference_open_profile(MwVisualReference *,const char *profile_path);
/* Capture the actual rotated framebuffer and produce the source AA-disabled
   intensity copy. Leaves the framebuffer intact; the GPU compositor may use
   transfer(physical ABGR240x400) and intensity(logical400x240) synchronously. */
bool mw_visual_reference_capture(MwVisualReference *,C3D_RenderTarget *);
bool mw_visual_reference_apply(MwVisualReference *,C3D_RenderTarget *,bool round_trip_only);
void mw_visual_reference_close(MwVisualReference *);
#endif
