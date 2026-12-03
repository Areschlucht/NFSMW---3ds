#ifndef MW_AMBIENT_SHADOW_RENDER_H
#define MW_AMBIENT_SHADOW_RENDER_H
#include <3ds.h>
#include <citro3d.h>
#include "mw_original_ambient_shadow.h"
#include "nfs_scene.h"
enum {MW_AMBIENT_SHADOW_RENDER_VERTICES=24};
/* One player/actor owner, loaded once. Stable address while drawing. Its one
 * 24-vertex linear buffer may be written once per C3D_FRAME_SYNCDRAW frame.
 * Different actors in the same frame need separate owners/buffers. */
typedef struct {
    C3D_Tex texture;C3D_BufInfo buffer;NfsVertex *vertices;
    bool texture_ready,ready;
} MwAmbientShadowRender;
typedef struct {
    shaderProgram_s *program;C3D_AttrInfo *attributes;
    int projection_location,model_location,lighting_location;
    const C3D_Mtx *projection,*view;
    float viewer_origin[3],world_scale;
    /* Actual camera eye and CarScale translation in original world units.
       The player/frontend bridge binds the latter from its admitted matrix. */
    float eye_source[3],car_position_source[3];
} MwAmbientShadowRenderConfig;
/* Zero initialize. Loading phase only; close only after caller GPU fence.
 * Existing ready owner is preserved on malformed file/allocation failure. */
bool mw_ambient_shadow_render_open(MwAmbientShadowRender *,const char *carshadow_t3x);
void mw_ambient_shadow_render_close(MwAmbientShadowRender *);
/* Pure bounded source->GPU vertex preparation. No SDK call/allocation/I/O.
 * Original world sourceXYZ maps viewer=(X,Z,-Y), then origin/scale. SourceUV
 * uses the same V=1-v adaptation as the existing NFM loader. Vertex color
 * includes original strip conversion and psModulate primary scaling.
 * Transactional. */
bool mw_ambient_shadow_render_pack(const MwOriginalAmbientShadowGeometry *,const float viewer_origin[3],
    float world_scale,NfsVertex out[MW_AMBIENT_SHADOW_RENDER_VERTICES]);
/* Draw only a fully produced original shadow, inside SYNCDRAW frame. Binds
 * main vehicle program/attributes/buffer and unlit lighting(1,0), alpha-test
 * off, GEQUAL reversed depth/color-write-only and SRCALPHA/INVSRCALPHA blending.
 * Does not touch RGB treatment/grade stages. Sets stage0 alpha constant for
 * the current shader's opaque output, then restores Texture0*PRIMARY_COLOR.
 * Caller restores vehicle lighting and any later material/depth policy. */
bool mw_ambient_shadow_render_draw(MwAmbientShadowRender *,const MwOriginalAmbientShadowGeometry *,
    const MwAmbientShadowRenderConfig *);
#endif
