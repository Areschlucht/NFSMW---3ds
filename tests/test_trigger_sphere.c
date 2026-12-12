#include "mw_trigger_sphere.h"
#include <assert.h>
#include <math.h>
int main(void){
    MwTriggerSphereObservation p={.trigger_radius=7,.body_radius=2,.body_position={9,0,0}};
    bool inside=false;
    assert(mw_trigger_sphere_body(&p,&inside)&&inside);
    p.body_position[0]=nextafterf(9,INFINITY);
    assert(mw_trigger_sphere_body(&p,&inside)&&!inside);
    p.body_position[0]=nextafterf(9,-INFINITY);
    assert(mw_trigger_sphere_body(&p,&inside)&&inside);
    p.body_position[0]=10;p.body_velocity[0]=-10;p.source_speed=10;p.seconds=.1f;
    assert(mw_trigger_sphere_body(&p,&inside)&&inside);
    p.body_velocity[0]=10;
    assert(mw_trigger_sphere_body(&p,&inside)&&!inside);
    /* Repro of a source radius7 ring losing point-only proximity at7.15m.
       The original body sphere still overlaps; no radius tuning is required. */
    p=(MwTriggerSphereObservation){.trigger_center={4257.524f,78.698f,9.291f},
        .trigger_radius=7,.body_position={4264.68f,78.698f,9.291f},.body_radius=2.27f};
    assert(mw_trigger_sphere_body(&p,&inside)&&inside);
    inside=true;p.body_radius=-1;assert(!mw_trigger_sphere_body(&p,&inside)&&inside);
    p.body_radius=2;p.body_velocity[1]=NAN;assert(!mw_trigger_sphere_body(&p,&inside)&&inside);
    p.body_velocity[1]=0;p.seconds=-1;assert(!mw_trigger_sphere_body(&p,&inside)&&inside);
    float speed=-1;assert(mw_trigger_body_speed((float[3]){3,4,0},&speed)&&speed==5);
    speed=19;assert(!mw_trigger_body_speed((float[3]){NAN,0,0},&speed)&&speed==19);
    return 0;
}
