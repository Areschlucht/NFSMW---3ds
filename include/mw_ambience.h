#ifndef MW_AMBIENCE_H
#define MW_AMBIENCE_H
#include <math.h>
#include <stdint.h>
#include <stddef.h>

enum { MW_AMBIENCE_BYTES = 8296 };

/* USA Ambience layer, native little-endian ParameterMapQuad16.
   Each child is indexed by (right << 1) | bottom. Leaves share sets. */
static inline unsigned mw_ambient_clip(const uint8_t *map, size_t bytes, float x, float y)
{
    /* AmbientCrossMap events resolved through MW_MUSIC.MPF, zones 0..8. */
    static const uint8_t clips[] = {35,36,37,32,34,33,31,39,38};
    if (!map || bytes != MW_AMBIENCE_BYTES || !isfinite(x) || !isfinite(y)) return clips[0];
    float left=-5320, right=4920, top=-1040, bottom=9200;
    unsigned node=0;
    for (unsigned depth=0; depth<32 && node<1021; ++depth) {
        const uint8_t *q=map+128+8*node;
        if (!q[0] && !q[1]) {
            unsigned set=q[2]+256u*q[3];
            if (set>=11) break;
            unsigned zone=map[76+4*set];
            return zone<sizeof clips ? clips[zone] : clips[0];
        }
        float cx=(left+right)*.5f, cy=(top+bottom)*.5f;
        unsigned offset=(x>=cx ? 4 : 0)+(y>=cy ? 2 : 0);
        node=q[offset]+256u*q[offset+1];
        if (x<cx) right=cx; else left=cx;
        if (y<cy) bottom=cy; else top=cy;
    }
    return clips[0];
}
#endif
