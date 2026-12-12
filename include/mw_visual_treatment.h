#ifndef MW_VISUAL_TREATMENT_H
#define MW_VISUAL_TREATMENT_H
#include <3ds.h>
#include <citro3d.h>
#include "mw_original_visual_look.h"
/* Native presentation adapter for the recovered GameCube visual-look graph.
 * Initialize zero and retain at a stable address until close. The source
 * response tables are byte-exact in the isolated PICA probe; PICA/GX combiner
 * arithmetic differs by up to3 RGB/1 alpha levels in the tested sample set.
 * This module performs no GPU readback, file I/O or frame synchronization in
 * draw. The caller supplies already captured source scene/intensity inputs. */
typedef struct {
    shaderProgram_s program;DVLB_s *shader;
    shaderProgram_s filter_program;DVLB_s *filter_shader;
    C3D_Tex scene,intensity;
    C3D_Tex filtered_gpu,intensity_gpu;
    C3D_RenderTarget *filtered_target,*intensity_target;
    C3D_LightEnv environment;C3D_Light light;C3D_LightLut responses[3];
    C3D_AttrInfo attributes;C3D_BufInfo buffers,fast_buffers,filter_buffers;void *vertices;
    MwOriginalVisualConstants constants;
    bool scene_ready,intensity_ready,program_ready,filter_program_ready,
        filtered_ready,gpu_intensity_ready,ready;
} MwVisualTreatment;
bool mw_visual_treatment_open(MwVisualTreatment *,const MwOriginalVisualConstants *,
    const unsigned char black[256],const unsigned char colour[256]);
/* Active C3D frame required. Target must be the physical240x400 top-screen
 * framebuffer. Scene is physical linear ABGR8: (py*240+px)*4. Intensity is
 * logical400x240: intensity[px*400+py]. Both inputs are borrowed only during
 * this call and remain unmodified. Uploads two cached256x512 textures and
 * submits one six-stage full-screen draw. The caller owns capture/fence order.
 * On return fragment lighting is unbound and combiner-buffer updates disabled;
 * subsequent ordinary draws must configure their own shader/TEV/attributes. */
bool mw_visual_treatment_draw(MwVisualTreatment *,C3D_RenderTarget *,
    const unsigned char *linear_abgr,const unsigned char *logical_intensity);
/* Identity presentation path for capture/upload/orientation validation. Same
 * physical input and texture crop, no intensity input or colour treatment.
 * Copies captured ABGR through texture0 with fragment lighting disabled. */
bool mw_visual_treatment_draw_copy(MwVisualTreatment *,C3D_RenderTarget *,
    const unsigned char *linear_abgr);
/* GPU-only path. Source is a borrowed RGBA8 VRAM256x512 render texture whose
 * viewport was240x400 at physical(0,0), rendered earlier in this active frame.
 * Three draws: source-copy RGB filter, limited-range I8 conversion, original
 * visual-look compositor. Intermediate VRAM targets are allocated by open.
 * No allocation, CPU readback/upload, file I/O or frame synchronization here.
 * PICA filter/combiner fixed-point results require their own measured bounds. */
bool mw_visual_treatment_apply(MwVisualTreatment *,const C3D_Tex *source_scene,
    C3D_RenderTarget *display);
/* Syncs outstanding GPU use before releasing resources. */
void mw_visual_treatment_close(MwVisualTreatment *);
#endif
