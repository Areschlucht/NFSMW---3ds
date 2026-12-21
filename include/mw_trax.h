#ifndef MW_TRAX_H
#define MW_TRAX_H
#include <stdbool.h>
#include <stdint.h>
enum { MW_TRAX_COUNT=26, MW_TRAX_ALL=(1u<<MW_TRAX_COUNT)-1 };
typedef struct {
    uint32_t mask[2];
    bool pursuit, shuffle;
} MwTrax;

static inline MwTrax mw_trax_defaults(void)
{
    MwTrax config = {.pursuit=true};
    const unsigned char modes[] = {
        1,2,2,2,2,2,2,2,3,2,2,1,2,2,1,1,2,1,0,1,2,1,2,2,3,2
    };
    for (unsigned i=0; i<MW_TRAX_COUNT; ++i)
        for (unsigned j=0; j<2; ++j)
            if (modes[i] & (1u<<j)) config.mask[j] |= 1u<<i;
    return config;
}

typedef struct { uint32_t remaining; unsigned last; } MwTraxCursor;
static inline unsigned mw_trax_pick(MwTraxCursor *c, uint32_t mask, bool shuffle, uint32_t random)
{
    mask &= MW_TRAX_ALL;
    if (!mask) return 0;
    c->remaining &= mask;
    if (!c->remaining) {
        c->remaining=mask;
        if (c->last && (mask & (mask-1))) c->remaining &= ~(1u<<(c->last-1));
    }
    unsigned rank=0;
    if (shuffle) {
        unsigned count=0;
        for (uint32_t m=c->remaining; m; m &= m-1) ++count;
        rank=random%count;
    }
    for (unsigned i=0; i<MW_TRAX_COUNT; ++i) {
        unsigned slot=(i+c->last)%MW_TRAX_COUNT;
        if (!(c->remaining & (1u<<slot))) continue;
        if (rank) { --rank; continue; }
        c->remaining &= ~(1u<<slot);
        return c->last=slot+1;
    }
    return 0;
}
#endif
