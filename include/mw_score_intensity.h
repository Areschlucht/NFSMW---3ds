#ifndef MW_SCORE_INTENSITY_H
#define MW_SCORE_INTENSITY_H

#include <stdbool.h>
#include <math.h>

/* Speech/SoundAI.cpp schedules MusicFlow at 10 Hz. The part numbers match
   MessageNewPart. Until audio callbacks are available, commit requested
   parts immediately instead of blocking for a PATH notification. */
enum {
    MW_SCORE_OFF = 0, MW_SCORE_LOSE = 1, MW_SCORE_ELUDE = 2,
    MW_SCORE_WIN = 3, MW_SCORE_NEUTRAL = 4
};

typedef struct {
    bool active, searching, cooldown;
    float distance_m, speed_mps, top_speed_mps;
    bool crash, hit_cop;           /* Event pulses, latched until the next tick. */
    bool boxed, high_pressure;     /* Collapse, high intensity with >0.5s to bust. */
    bool strategy;                /* SoundAI strategy focus releases the early cap. */
} MwScoreInput;

typedef struct {
    float fraction, level, speed, distance;
    unsigned part, elapsed, lost, since_crash, since_hit, since_boost;
    bool restrained, crash_pending, hit_pending;
} MwScoreIntensity;

static inline void mw_score_set_part(MwScoreIntensity *s, unsigned part)
{
    s->part = part;
    s->elapsed = 0;
    if (part == MW_SCORE_ELUDE) s->speed = 0;
}

static inline float mw_score_adjust(float level, float target)
{
    return level * .99f + target * .01f;
}

static inline void mw_score_tick(MwScoreIntensity *s, const MwScoreInput *in)
{
    const float top = in->top_speed_mps > 0 ? in->top_speed_mps : 160.f * .44704f;
    const float v = fabsf(in->speed_mps);
    const bool lost = in->searching || in->cooldown;
    const bool regained = !lost && s->lost != 0;
    s->lost = lost ? s->lost + 1 : 0;
    s->since_crash = s->crash_pending ? 0 : s->since_crash + 1;
    s->since_hit = s->hit_pending ? 0 : s->since_hit + 1;
    s->crash_pending = s->hit_pending = false;
    ++s->since_boost;
    ++s->elapsed;
    s->speed = .95f * s->speed + .05f * v;
    if (in->distance_m > 0)
        s->distance = .97f * s->distance + .03f * in->distance_m;

    /* Reacquire can jump directly to a different part. Preserve its exact
       starting level for this control message. */
    if (regained && (s->part == MW_SCORE_WIN || s->part == MW_SCORE_ELUDE)) {
        bool close = in->distance_m <= 50.f;
        mw_score_set_part(s, close ? MW_SCORE_LOSE : MW_SCORE_NEUTRAL);
        s->level = close ? .5f : .8f;
        return;
    }
    if (regained && s->part == MW_SCORE_NEUTRAL) s->level = 1.f;

    const bool slow = v < top * .125f;
    const bool close = s->distance < 32.f;
    const bool fast = s->speed > top * .5f;
    const unsigned last = s->since_hit < s->since_crash ? s->since_hit : s->since_crash;
    switch (s->part) {
    case MW_SCORE_NEUTRAL:
    case MW_SCORE_LOSE: {
        const bool neutral = s->part == MW_SCORE_NEUTRAL;
        const float peak = neutral ? 1.f : .86f;
        if (!neutral && slow && in->high_pressure) {
            s->level = 1.f;
        } else {
            if (!neutral && s->level >= .93f) s->level = .8f;
            bool raise = neutral ? close : v < top * .375f;
            s->level = mw_score_adjust(s->level, raise ? peak : 0.f);
            if (s->since_crash < 25) s->level = mw_score_adjust(s->level, peak);
            if (s->since_hit < 25) s->level = mw_score_adjust(s->level, peak);
        }
        if (!neutral) {
            if (s->lost > 40) {
                mw_score_set_part(s, v < top * .35f ? MW_SCORE_ELUDE : MW_SCORE_WIN);
                s->level = 1.f;
            } else if (s->elapsed >= 450 && (fast || s->elapsed > 900)) {
                mw_score_set_part(s, MW_SCORE_NEUTRAL);
                s->level = .65f;
            }
            break;
        }
        if (s->restrained) {
            if (s->level > .5f) s->level = .5f;
            if (!in->cooldown) {
                if (s->elapsed <= 300 && !in->strategy) break;
                s->restrained = false;
                s->level = 1.f;
                s->elapsed = 0;
            }
        }
        if (slow && in->boxed) {
            mw_score_set_part(s, MW_SCORE_LOSE);
            s->level = .86f;
        } else if (slow && s->lost > 40 && s->since_crash > 40) {
            mw_score_set_part(s, MW_SCORE_ELUDE);
        } else if (in->cooldown) {
            mw_score_set_part(s, v >= top * .35f ? MW_SCORE_WIN : MW_SCORE_ELUDE);
        } else if (s->elapsed >= 300) {
            if (s->speed < top * .125f && lost) mw_score_set_part(s, MW_SCORE_ELUDE);
            else if (fast) mw_score_set_part(s, MW_SCORE_WIN);
            else if (close) {
                mw_score_set_part(s, MW_SCORE_LOSE);
                s->level = .35f;
            }
        }
        break;
    }
    case MW_SCORE_WIN:
        s->level = mw_score_adjust(s->level, fast ? 1.f : 0.f);
        if (last < 20) s->level = .25f;
        if (last > 100 && s->since_boost > 100 && v > top * .8f) {
            s->level *= 1.15f;
            if (s->level > 1.f) s->level = 1.f;
            s->since_boost = 0;
        }
        if (slow && in->boxed) mw_score_set_part(s, MW_SCORE_LOSE);
        else if (lost && s->speed < top * .125f) mw_score_set_part(s, MW_SCORE_ELUDE);
        else if (s->elapsed > 900) mw_score_set_part(s, MW_SCORE_NEUTRAL);
        break;
    case MW_SCORE_ELUDE:
        /* SoundAI's absolute speed threshold is 10 mph. */
        s->level = mw_score_adjust(s->level, s->speed > 4.4704f ? 1.f : 0.f);
        if (s->speed > top * .45f) mw_score_set_part(s, MW_SCORE_WIN);
        break;
    }
}

/* dt in seconds. Pass a zero-initialized state, and mark active throughout
   search and cooldown. Pause by passing zero dt with the pursuit active. */
static inline unsigned mw_score_intensity_step(MwScoreIntensity *s,
                                               const MwScoreInput *in, float dt)
{
    if (!in->active) {
        *s = (MwScoreIntensity){0};
        return 0;
    }
    if (dt > 0 && isfinite(dt)) {
        if (!s->part) {
            s->part = MW_SCORE_NEUTRAL;
            s->since_crash = s->since_hit = 101;
            s->restrained = true;
        }
        s->crash_pending |= in->crash;
        s->hit_pending |= in->hit_cop;
        /* Bound catch-up after a suspended frame. */
        s->fraction += dt > 1.f ? 10.f : dt * 10.f;
        while (s->fraction >= 1.f) {
            s->fraction -= 1.f;
            mw_score_tick(s, in);
        }
    }
    return (unsigned)(127.f * s->level);
}
#endif
