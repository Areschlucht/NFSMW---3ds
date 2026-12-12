#ifndef MW_FENG_FONT_H
#define MW_FENG_FONT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Borrowed immutable converted original font metrics. Atlases are separate
 * NFR1 resources, bound by their original texture key and archive SHA-256. */
typedef struct {const unsigned char *data;size_t bytes;} MwFengFont;
typedef struct {
    uint16_t unicode;uint8_t width,height;uint16_t u,v;
    int8_t advance_y,offset_x,offset_y;uint8_t kern_count;
    uint16_t kern_index;int16_t advance_x;
} MwFengFontGlyph;
typedef struct {
    const char *name,*texture_name;
    const unsigned char *metrics_archive_sha256,*metrics_chunk_sha256,*atlas_archive_sha256;
    uint32_t font_key,texture_key,glyph_count,kern_count,atlas_width,atlas_height;
    uint32_t source_version,source_flags,source_size_word;
    int32_t height,center_x,center_y;
    uint32_t ascent,descent;
    float baseline_offset,leading_scale;
} MwFengFontInfo;
/* Allocation/I/O free. Failed calls preserve output. Font data must stay alive
 * and unchanged while the view is used. Missing Unicode has no guessed glyph. */
bool mw_feng_font_open(MwFengFont *,const void *,size_t);
bool mw_feng_font_info(const MwFengFont *,MwFengFontInfo *);
bool mw_feng_font_glyph(const MwFengFont *,uint16_t unicode,MwFengFontGlyph *);
/* Original indexed GetKern semantics: glyph=current character, previous=the
 * preceding Unicode. A missing pair is success with zero adjustment. */
bool mw_feng_font_kerning(const MwFengFont *,uint16_t unicode,uint16_t previous,int32_t *);
/* Preserve the original 24 state words without assigning guessed semantics
 * to unused or union-typed fields. */
bool mw_feng_font_state(const MwFengFont *,unsigned index,uint32_t *);
#endif
