#ifndef MW_SCORE_PLAYER_H
#define MW_SCORE_PLAYER_H
#include "mw_score_graph.h"
#include "mw_score_intensity.h"

/* The music worker owns the actual file. Advance this cursor only when
   requesting a new file, never once per rendered frame. */
typedef struct {
    MwScoreIntensity intensity;
    unsigned bank, node, event, control;
    bool playing, blocked;
} MwScorePlayer;

static inline void mw_score_observe(MwScorePlayer *p, const MwScoreInput *in, float dt)
{
    p->control = mw_score_intensity_step(&p->intensity, in, dt);
    if (!in->active) p->blocked = false;
}

static inline int mw_score_next(MwScorePlayer *p)
{
    /* MusicFlow part numbers differ from Pathfinder event numbers. */
    static const unsigned events[] = {17, 11, 13, 12, 10};
    unsigned part = p->intensity.part;
    if (part >= sizeof events / sizeof events[0]) return -1;
    unsigned event = events[part];
    if (!p->playing) p->bank = p->bank % MW_SCORE_BANKS + 1;
    if (!p->playing || event != p->event) {
        p->node = mw_score_entry(p->bank, event);
        p->event = event;
    }
    return mw_score_step(p->bank, &p->node, p->control);
}
#endif
