#ifndef MW_MUSIC_PLAYLIST_H
#define MW_MUSIC_PLAYLIST_H
#include <stdbool.h>
/* USA DefPlay flags indexed by zero-based MW_MUSIC clip. The splash
   and non-jukebox segments are not eligible for normal track rotation. */
static inline unsigned mw_music_next(unsigned current,bool driving)
{
    enum { OFF=0, FE=1, IG=2, AL=3 };
    static const unsigned char modes[]={
        OFF,FE,IG,IG,IG,IG,IG,IG,IG,AL,IG,IG,FE,IG,
        IG,FE,FE,IG,FE,OFF,FE,IG,FE,IG,IG,AL,IG
    };
    unsigned mask=driving?IG:FE;
    for(unsigned i=0;i<sizeof modes;i++){
        current=(current+1)%sizeof modes;
        if(modes[current]&mask)return current;
    }
    return 0;
}
#endif
