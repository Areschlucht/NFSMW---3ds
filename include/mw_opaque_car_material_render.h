#ifndef MW_OPAQUE_CAR_MATERIAL_RENDER_H
#define MW_OPAQUE_CAR_MATERIAL_RENDER_H
#include <3ds.h>
#include <citro3d.h>
#include <stdbool.h>
#include <stdint.h>
enum {MW_OPAQUE_CAR_MAX_VERTICES=262144,MW_OPAQUE_CAR_MAX_BATCHES=256};
/* Linear GPU memory, held unchanged through the caller's frame fence. Positions
 * and source normals may have independent per-range transforms. Colors are
 * actual source raster RGBA8 channels converted to floats /255, not a light
 * approximation. Base UV already follows the caller's source/PICA adaptation. */
typedef struct {
    float position[3],source_normal[3],base_uv[2],colour0[4],colour1[4];
} MwOpaqueCarMaterialVertex;
typedef struct {
    uint32_t first,count;
    C3D_Tex *base,*environment;
    C3D_Mtx model_view,normal_view;
    /* Original cache words, explicit RRGGBBAA, not C3D ABGR packing. */
    uint32_t k0_rgba,k1_rgba;
    uint8_t source_blend_mode,source_alpha_test_mode;
    bool material_enabled;
    /* Explicit image-transport adaptation after source sphere coordinates.
       True maps nativeV=1-sourceV for raw native rows matching source rows. */
    bool environment_v_flip;
} MwOpaqueCarMaterialBatch;
typedef struct {
    const MwOpaqueCarMaterialVertex *vertices;uint32_t vertex_count;
    const MwOpaqueCarMaterialBatch *batches;uint32_t batch_count;
    const C3D_Mtx *projection;C3D_RenderTarget *output;
} MwOpaqueCarMaterialDraw;
typedef struct {
    C3D_Tex colour1;C3D_RenderTarget *transport;
    C3D_Tex *neutral_2d; /* Borrowed, live 2D bindings for texture units1/2. */
    DVLB_s *shader;shaderProgram_s program;
    C3D_AttrInfo attributes;C3D_BufInfo buffers;
    int projection_location,model_location,normal_location,selector_location,environment_uv_location;
    bool texture_ready,program_ready,ready;
} MwOpaqueCarMaterialRender;
/* Zero initialize. Owns one cached256x512 RGBA8 projection texture/depth target.
 * Caller fences GPU before close. Open/close are loading-only operations.
 * neutral_2d is caller-owned and must remain live until units1/2 are rebound
 * or C3D_Fini completes. This SDK cannot bind NULL on those units. */
bool mw_opaque_car_material_render_open(MwOpaqueCarMaterialRender *,C3D_Tex *neutral_2d);
void mw_opaque_car_material_render_close(MwOpaqueCarMaterialRender *);
/* Pure bounded validation. Only actual source blend0 and alpha-test modes0/2
 * are supported. Transparent/cutout ranges require their own faithful path. */
bool mw_opaque_car_material_render_validate(const MwOpaqueCarMaterialDraw *);
/* Inside active SYNCDRAW frame. One C1 transport pass, then diffuse/highlights
 * per range in original range order. No readback, allocation, file I/O or sync.
 * The output target must have RGBA8 and depth, with a240x400 viewport. A
 * 256x512 parent R2T is accepted; its viewport is restored explicitly.
 * Returns neutral texture0*primary TEV, no fragment lighting/buffer updates,
 * and the output/viewport restored. Units1/2 retain the live neutral texture;
 * unit0 is unbound. Caller rebinds its program/attributes and
 * later depth/material policy. Overlapping coplanar primitives within one
 * range must be split by the caller to avoid repeated additive highlights.
 * This is the source graph with measured PICA/GX precision differences; it is
 * not a byte-identical combiner or a complete car-material renderer. */
bool mw_opaque_car_material_render_draw(MwOpaqueCarMaterialRender *,const MwOpaqueCarMaterialDraw *);
#endif
