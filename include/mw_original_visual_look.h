#ifndef MW_ORIGINAL_VISUAL_LOOK_H
#define MW_ORIGINAL_VISUAL_LOOK_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum { MW_VISUAL_LOOK_SIDE=64,MW_VISUAL_LOOK_BYTES=64*64*4 };
typedef struct {const unsigned char *data;size_t bytes;uint32_t count;} MwOriginalVisualLooks;
typedef struct {
    uint32_t key;const char *name;
    float black_curve[16],colour_curve[16],detail_curve[16],colour_tint[4];
    float black_intensity,colour_intensity,desaturation,detail_intensity;
} MwOriginalVisualLook;
typedef struct {unsigned char desaturation[4],tint[4],glow[4];} MwOriginalVisualConstants;
typedef struct {
    unsigned char scene[4],intensity[4],black_sample[4],colour_sample[4];
} MwOriginalVisualTexels;
bool mw_original_visual_looks_open(MwOriginalVisualLooks *,const void *,size_t);
bool mw_original_visual_look_get(const MwOriginalVisualLooks *,uint32_t,MwOriginalVisualLook *);
/* UpdateVisualLook's direct source selection only: state1 COPCAM, state2
 * MIDDAY(default)/SUNSET. Dynamic blend/UVES/pulse state is not inferred. */
bool mw_original_visual_look_select(const MwOriginalVisualLooks *,unsigned state,unsigned time_of_day,MwOriginalVisualLook *);
/* Original cubic scalar leaf802E6548. Uses Y at offsets4,20,36,52;
 * authored X coordinates are not used by this source function. */
bool mw_original_visual_curve(const float matrix[16],float input,float *output);
/* Original UpdateIndirectTexture CPU table, in original big-endian word
 * byte order: [0,black,colour,0]. Offset=(blackInput*64+colourInput)*4.
 * This is a TWO-DIMENSIONAL indirect texture, not an RGB->RGB colour LUT.
 * Caller owns output; no allocation/fileI/O. Capacity is exactly16384bytes. */
bool mw_original_visual_lookup(const MwOriginalVisualLook *,bool disable_black,bool disable_colour,void *,size_t);
/* Original RenderMWVisualLook float*255 -> truncate -> low8bit constants.
 * These belong to full-screen GX stages, never direct per-object RGB gains. */
bool mw_original_visual_constants(const MwOriginalVisualLook *,MwOriginalVisualConstants *);
/* Five original regular TEV stages AFTER texture addressing/filtering/swaps.
 * Returns unblended RGBA, including source intensity-dependent output alpha.
 * Sampling, EFB copies, swap replication and framebuffer blend are caller
 * boundaries. This does not substitute a single RGB tint for those inputs. */
bool mw_original_visual_combine(const MwOriginalVisualConstants *,const MwOriginalVisualTexels *,unsigned char output_rgba[4]);
#endif
