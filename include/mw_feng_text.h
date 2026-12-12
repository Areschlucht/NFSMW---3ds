#ifndef MW_FENG_TEXT_H
#define MW_FENG_TEXT_H
#include "mw_feng_font.h"
typedef enum {
    MW_FENG_TEXT_OK=0,MW_FENG_TEXT_INVALID,MW_FENG_TEXT_UNSUPPORTED_MARKUP,
    MW_FENG_TEXT_CALLBACK_STOPPED
} MwFengTextStatus;
typedef struct {
    const uint16_t *text;size_t length; /* Excludes NUL; embedded NUL is invalid. */
    uint32_t object_flags,format,max_width;int32_t leading;
    /* Explicit original GetLineWidth pointer-low-bits input. The shipped code
     * uses this address, not the previous glyph, for width-only kerning. An
     * original heap address is not present in the authored FNG. A native port
     * may pass its actual string pointer's low16 bits, preserving the original
     * algorithm but not claiming identical GameCube allocation/centering. */
    uint16_t source_string_address_low16;
} MwFengTextRequest;
typedef struct {
    uint32_t source_index;uint16_t unicode;
    float x0,y0,x1,y1,z,u0,v0,u1,v1;
} MwFengTextQuad;
typedef bool (*MwFengTextEmit)(void *,const MwFengTextQuad *);
typedef struct {
    float first_line_width,text_height,final_x,final_y;
    uint32_t quad_count,missing_glyphs,line_count;
} MwFengTextMetrics;
/* Local original FE coordinates, before parent/object transform and color.
 * Format: H-center1,H-right2,V-center4,V-bottom8,word-wrap16. Unknown format
 * bits and enabled $icon$ markup are rejected before any emission. Missing
 * glyphs follow the original skip behavior and are counted explicitly.
 * Callback may be NULL for measurement. Only a successful call publishes
 * metrics; callback failure can follow earlier emitted quads. */
MwFengTextStatus mw_feng_text_layout(const MwFengFont *,const MwFengTextRequest *,
    MwFengTextEmit,void *,MwFengTextMetrics *);
#endif
