#ifndef MW_MUSIC_PLAYLIST_H
#define MW_MUSIC_PLAYLIST_H
#include "mw_trax.h"
static inline unsigned mw_music_next(unsigned current, bool driving)
{
    MwTraxCursor cursor = {.last=current<=MW_TRAX_COUNT ? current : 0};
    return mw_trax_pick(&cursor, mw_trax_defaults().mask[driving], false, 0);
}
#endif
