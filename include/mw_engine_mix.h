#ifndef MW_ENGINE_MIX_H
#define MW_ENGINE_MIX_H
#include "mw_ginsu_bindings.h"
#include <math.h>

typedef struct {
    uint32_t key;
    float threshold, low, high, lift;
} MwEngineMixProfile;

typedef struct {
    MwEngineMixProfile profile;
    float volume, previous, torque[3], delta[4], gain;
    unsigned tick;
} MwEngineMix;

static inline bool mw_engine_mix_init(MwEngineMix *m, const MwGinsuBinding *binding)
{
    static const MwEngineMixProfile profiles[] = {
#include "mw_engine_mix.inc"
    };
    if (binding->master_volume>32767 || binding->accel_volume>32767) return false;
    for (unsigned i=0; i<sizeof profiles/sizeof profiles[0]; ++i) {
        if (profiles[i].key!=binding->engineaudio_key) continue;
        *m=(MwEngineMix){.profile=profiles[i],
            .volume=(binding->master_volume/32767.f)*(binding->accel_volume/32767.f)};
        return true;
    }
    return false;
}

/* Worker-local approximation of the single-Ginsu path. One observation per
   native audio packet. No access to live physics or files on this thread. */
static inline void mw_engine_mix_packet(MwEngineMix *m, int16_t *pcm, unsigned frames,
                                         float rpm, float throttle)
{
    m->delta[m->tick%4]=m->tick ? rpm-m->previous : 0;
    m->previous=rpm;
    m->torque[m->tick%3]=100.f*throttle;
    ++m->tick;
    float torque=fminf(1.f,(m->torque[0]+m->torque[1]+m->torque[2])/105.f);
    float delta=(m->delta[0]+m->delta[1]+m->delta[2]+m->delta[3])*.25f;
    const MwEngineMixProfile *p=&m->profile;
    float amount=fminf(1.f,fabsf(delta+10.f)/p->threshold);
    float accel=p->low+amount*(p->high-p->low);
    /* With no AEMS layer yet, preserve the existing grain signal on
       profiles that would otherwise have no audible idle at all. */
    float lift=p->lift>0 ? p->lift : p->low;
    float target=m->volume*(lift+torque*(accel-lift));
    float limit=7000.f/32767.f;
    float step=fmaxf(-limit,fminf(limit,target-m->gain));
    int start=(int)(m->gain*32767.f);
    int end=(int)((m->gain+step)*32767.f);
    int ramp=start*65536;
    int increment=((end-start)*65536)/(int)frames;
    for (unsigned i=0;i<frames;++i) {
        ramp+=increment;
        pcm[i]=(int16_t)((pcm[i]*(ramp>>16))>>15);
    }
    m->gain+=step;
}
#endif
