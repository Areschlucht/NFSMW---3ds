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
    C3D_Tex scene,intensity;
    C3D_LightEnv environment;C3D_Light light;C3D_LightLut responses[3];
    C3D_AttrInfo attributes;C3D_BufInfo buffers;void *vertices;
    MwOriginalVisualConstants constants;
    bool scene_ready,intensity_ready,program_ready,ready;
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
/* Syncs outstanding GPU use before releasing resources. */
void mw_visual_treatment_close(MwVisualTreatment *);
#endif
