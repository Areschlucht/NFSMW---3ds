#ifndef MW_IMPACT_CONTACT_H
#define MW_IMPACT_CONTACT_H
#include "mw_body_world.h"
#include <math.h>

/* One strongest committed player hit per audio frame. The original
   Effects::DoHit uses closing velocity squared to gate the impact, and
   the owner's impulse (not speed) for its material-specific ramp. */
typedef struct {
    bool car, side;
    float magnitude;
} MwImpactContact;

static inline void mw_impact_observe(MwImpactContact *best, bool car, bool wood,
                                     float closing_squared, float impulse, float front)
{
    if (!isfinite(closing_squared) || closing_squared<=1.f ||
        !isfinite(impulse) || !isfinite(front)) return;
    float low=wood?.5f:1.f, high=car?15.5f:30.f;
    if (impulse<=low) return;
    float t=fminf(1.f,(impulse-low)/(high-low));
    /* carhitcar/carhitwall and carhitwood AudioQuadratic in USA ATTRIBUTES. */
    float magnitude=wood?fminf(1.f,.05f+2.f*t):1.8f*t-.8f*t*t;
    if (magnitude<=best->magnitude) return;
    /* WorldConn::ChooseAudioAttributes uses the default side sound for
       wall rear hits. Car rear hits share the front collection. */
    *best=(MwImpactContact){car,front>=-.707f && (!car || front<=.707f),magnitude};
}

static inline void mw_impact_event(MwImpactContact *best, const MwBodyWorldEvent *e,
                                   uint32_t owner, const float forward[3])
{
    unsigned kind=e->type_flags&0xe0000000u;
    bool car=kind==0x20000000u;
    if (!car && kind!=0x40000000u) return;
    bool second=car && owner==e->object_b;
    if (!second && owner!=e->object_a) return;
    uint32_t surface=second?e->object_a_surface:e->object_b_surface;
    if (car && surface!=0x99da6531u) return; /* OnHitObject only binds carbody. */
    float speed2=0,front=0;
    for (unsigned i=0;i<3;i++) {
        speed2+=e->closing_velocity[i]*e->closing_velocity[i];
        front+=forward[i]*e->normal[i];
    }
    mw_impact_observe(best,car,surface==0x52e42012u,speed2,
                      second?e->impulse_b:e->impulse_a,second?-front:front);
}
#endif
