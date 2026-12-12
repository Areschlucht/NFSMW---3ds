#ifndef MW_PROJECTED_SHADOW_RENDER_H
#define MW_PROJECTED_SHADOW_RENDER_H
#include "mw_ambient_shadow_render.h"
#include "mw_original_projected_shadow.h"
enum {MW_PROJECTED_SHADOW_MAX_INDICES=MW_PROJECTED_SHADOW_MAX_VERTICES*3};
/* Stable owner; write once per fenced SYNCDRAW frame. All storage is allocated
 * at loading, including the strip-to-triangle index buffer. */
typedef struct {
    C3D_Tex texture;C3D_BufInfo buffer;NfsVertex *vertices;uint16_t *indices;
    bool texture_ready,ready;
} MwProjectedShadowRender;
bool mw_projected_shadow_render_open(MwProjectedShadowRender *,const char *shadowramp_t3x);
void mw_projected_shadow_render_close(MwProjectedShadowRender *);
/* Caller supplies separate full-capacity output arrays. Validates the whole
 * geometry before writing; no large temporary arrays or allocation. */
bool mw_projected_shadow_render_pack(const MwOriginalProjectedShadowGeometry *,const float origin[3],float scale,
    NfsVertex vertices[MW_PROJECTED_SHADOW_MAX_VERTICES],uint16_t indices[MW_PROJECTED_SHADOW_MAX_INDICES],unsigned *index_count);
/* One ordered triangle-list submission preserves strip winding/order while
 * sharing the original common material/color. Restores GPU alpha selection. */
bool mw_projected_shadow_render_draw(MwProjectedShadowRender *,const MwOriginalProjectedShadowGeometry *,const MwAmbientShadowRenderConfig *);
#endif
