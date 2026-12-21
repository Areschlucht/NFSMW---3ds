#include "mw_score_intensity.h"
#include <assert.h>
#include <stdio.h>

static unsigned advance(MwScoreIntensity *s, MwScoreInput in, int frames, float dt)
{
    unsigned value = 0;
    for (int i = 0; i < frames; ++i) {
        value = mw_score_intensity_step(s, &in, dt);
        assert(value <= 127);
    }
    return value;
}

int main(void)
{
    MwScoreInput in = {.active=true, .top_speed_mps=80, .distance_m=10};
    MwScoreIntensity s = {0}, other = {0};
    assert(advance(&s, in, 30*30, 1.f/30) == 63);
    assert(advance(&other, in, 60*30, 1.f/60) == 63);
    assert(s.elapsed == 300 && other.elapsed == 300);
    assert(advance(&s, in, 1, .1f) == 127);
    assert(!s.restrained);
    assert(advance(&s, in, 300, .1f) == 44);
    assert(s.part == MW_SCORE_LOSE);
    in.high_pressure = true;
    assert(advance(&s, in, 1, .1f) == 127);
    in.high_pressure = false;
    in.searching = true;
    advance(&s, in, 40, .1f);
    assert(s.part == MW_SCORE_LOSE);
    assert(advance(&s, in, 1, .1f) == 127 && s.part == MW_SCORE_ELUDE);
    in.searching = false;
    in.distance_m = 50;
    assert(advance(&s, in, 1, .1f) == 63 && s.part == MW_SCORE_LOSE);
    in.active = false;
    assert(advance(&s, in, 1, 0) == 0 && !s.part);
    in.active = true;
    in.cooldown = true;
    in.speed_mps = 60;
    advance(&s, in, 1, .1f);
    assert(s.part == MW_SCORE_WIN);
    in.cooldown = false;
    in.distance_m = 51;
    assert(advance(&s, in, 1, .1f) == 101 && s.part == MW_SCORE_NEUTRAL);
    in.strategy = true;
    assert(advance(&s, in, 1, .1f) == 127);
    advance(&s, in, 300, .1f);
    assert(s.part == MW_SCORE_WIN);
    in.crash = true;
    advance(&s, in, 1, .05f);
    in.crash = false;
    assert(advance(&s, in, 1, .05f) == 31);
    assert(advance(&s, in, 300, 0) == 31 && s.since_crash == 0);
    in.speed_mps = 70;
    advance(&s, in, 200, .1f);
    assert(s.level > .9f);
    in.speed_mps = 0;
    in.boxed = true;
    advance(&s, in, 1, .1f);
    assert(s.part == MW_SCORE_LOSE);
    puts("Pursuit intensity, frame independence, transitions and cooldown passed");
}
