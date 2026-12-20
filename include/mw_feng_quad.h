#ifndef MW_FENG_QUAD_H
#define MW_FENG_QUAD_H
#include "mw_feng_transform.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    MwFengObjectData object;
    float upper_left[2],lower_right[2];
} MwFengImageData;
typedef struct { float x,y,z,u,v;uint32_t epoly_rgba; } MwFengQuadVertex;
typedef struct {
    MwFengQuadVertex vertices[4];
    uint32_t epoly_flags,raster_color_scale;
} MwFengQuad;
enum { MW_FENG_QUAD_INVALID=0, MW_FENG_QUAD_OK=1,
       MW_FENG_QUAD_SKIP=2, MW_FENG_QUAD_UNSUPPORTED=-1 };
enum { MW_FENG_QUAD_CLIPPING=1, MW_FENG_QUAD_MULTI_TEXTURE=2 };
/* Generic original AddPoly rectangle for glyphs and image callers. Transform
 * excludes screen center; UVs/colors are already converted. Original output Z
 * is forced back to input z after transforming the point. No clipping. */
int mw_feng_quad_rect(const float transform[16],float x0,float y0,float x1,float y1,
    float z,float u0,float v0,float u1,float v1,const uint32_t colors[4],MwFengQuad *);
/* Original FEngColorToEpolyColor packing, numerical0xRRGGBBAA regardless of host
 * endianness. Decode channels explicitly before writing little-endian GPU data. */
bool mw_feng_quad_color(const int32_t bgra[4],uint32_t *output);
/* Original source640x480 vertices, TL/TR/BR/BL. Transform has no screen-center
 * offset; this helper adds original(320,240). All vertex Z is reset to1.
 * Type1=image uses effective color, type9=coloredimage uses vertex colors
 * directly. Other types or any unsupported_operations are explicit unsupported.
 * Flags1/8 or source object alpha0 skip. Non-OK preserves output.
 * epoly_rgba is original packed half RGBA. Original psModulate doubles raster
 * RGB AND alpha in TEV stage0 before multiplying texture in stage1. It is not
 * full-range unscaled PICA modulation input. No GPU rounding equivalence claimed.
 * Source texture dimensions1..32767; UV accounts for original power2 padding. */
int mw_feng_quad_make(uint32_t type,uint32_t object_flags,const MwFengImageData *,
    const int32_t vertex_color_bgra[4][4],const float transform[16],
    const int32_t effective_color_bgra[4],uint32_t width,uint32_t height,
    uint32_t unsupported_operations,MwFengQuad *output);
/* Pure original traversal helpers, separate from rendered transforms. Group
 * traversal ignores Size and uses FEng quaternion/matrix arithmetic. Parent
 * and view may be NULL for identity; both outputs are required and distinct.
 * Source alpha0 returns SKIP, preserving outputs. Caller owns editor-mode and
 * object visibility policy. Only positive sort_depth values are queued. Original
 * stable ascending sort preserves traversal ties IN THE ARRAY; RenderObjectList
 * consumes it in reverse, drawing descending depth and reverse traversal ties. */
int mw_feng_quad_group_traversal(const MwFengObjectData *,const float parent[16],
    const float view[16],float output_context[16],float output_context_view[16]);
int mw_feng_quad_sort_depth(const MwFengObjectData *,const float view[16],float *depth);
#endif
