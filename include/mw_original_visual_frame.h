#ifndef MW_ORIGINAL_VISUAL_FRAME_H
#define MW_ORIGINAL_VISUAL_FRAME_H
#include "mw_original_visual_look.h"
typedef enum {MW_VISUAL_CLAMP=0,MW_VISUAL_REPEAT=1,MW_VISUAL_MIRROR=2} MwOriginalVisualWrap;
typedef struct {MwOriginalVisualWrap wrap_s,wrap_t;bool linear;} MwOriginalVisualSampler;
/* Fixed source AA-disabled vertical texture-copy filter ID8. The caller must
 * explicitly select I8conversion rounding: true=Dolphin hardwaretested GPU
 * backend, false=its legacy software floor implementation. This distinction
 * remains a console image-validation boundary. RGBA input/source RGB8 only.
 * Copies are same-size; original capture/destination dimensions are caller
 * admission inputs. Input/output allocations must not overlap. */
bool mw_original_visual_intensity_copy(const unsigned char *rgba,size_t source_stride,unsigned width,unsigned height,
    bool aa_enabled,bool round_intensity,unsigned char *intensity,size_t intensity_stride);
/* Original indirect matrix quantization + GX S17.7 addressing, followed by
 * explicit admitted sampler state. Raw table is original CPUword bytes.
 * Produces256 post-swap black/colour scalar responses for sampled I8 values.
 * Sampler must come from actual texture binding; no default is invented. */
bool mw_original_visual_response(const void *table,size_t bytes,const MwOriginalVisualSampler *,unsigned char black[256],unsigned char colour[256]);
/* Same-grid, post-copy CPUreference: original source RGBA and sampled I8,
 * admitted256responses, five regular TEVstages, no framebuffer alpha blend.
 * Caller handles actual original screenquad interpolation/resizing if grids
 * differ. RGBA output may alias the source exactly; other overlap refused. */
bool mw_original_visual_frame(const MwOriginalVisualConstants *,const unsigned char *rgba,size_t source_stride,
    const unsigned char *sampled_intensity,size_t intensity_stride,unsigned width,unsigned height,
    const unsigned char black[256],const unsigned char colour[256],unsigned char *output,size_t output_stride);
#endif
