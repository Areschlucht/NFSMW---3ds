#ifndef ROCKPORT_STREET_H
#define ROCKPORT_STREET_H
#include "mw_traffic.h"
#include "driving_controller.h"
#include <math.h>

enum { STREET_COUNT=MW_TRAFFIC_MAX_ACTORS };
static inline void street_lane(MwTrafficCar *c)
{
    /* The next graph step samples the centerline afresh. */
    c->position[2]+=1.55f*c->forward[0];
    c->position[0]-=1.55f*c->forward[2];
}
static inline bool street_spawn(const MwTrafficWorld *w,MwTrafficCar *cars,unsigned i,
    const DriveState *p,float h,const float o[3],unsigned attempt)
{
    float point[]={p->z+o[2],h+o[1],p->x+o[0]},u;
    uint16_t segment;
    MwTrafficCar a;
    if(!mw_traffic_nearest(w,point,40,&segment,&u,NULL,NULL,NULL)||
       !mw_traffic_start(w,&a,segment,0,u,0,NULL,NULL,NULL)||
       fabsf(a.position[1]-point[1])>5)return false;
    bool behind=!attempt&&i%4==3;
    bool flip=a.forward[0]*cosf(p->heading)+a.forward[2]*sinf(p->heading)<0;
    if(flip!=behind&&!mw_traffic_start(w,&a,segment,1,1-u,0,NULL,NULL,NULL))return false;
    float remaining=attempt?95+(attempt*17+i*13)%60:32+16*i;
    while(remaining>0){
        float step=fminf(8,remaining);
        a.speed=10*step;
        if(mw_traffic_step(w,&a,.1f,NULL,NULL,NULL)!=1)return false;
        remaining-=step;
    }
    if((i&1)&&!mw_traffic_start(w,&a,a.segment,!a.direction,1-a.u,0,NULL,NULL,NULL))return false;
    a.speed=9+i%5;
    MwTrafficCar probe=a;
    for(int tick=0;tick<5;tick++)if(mw_traffic_step(w,&probe,.1f,NULL,NULL,NULL)!=1)return false;
    street_lane(&a);
    if(hypotf(a.position[0]-point[0],a.position[2]-point[2])<(attempt?65:20))return false;
    for(unsigned j=0;j<STREET_COUNT;j++)
        if(j!=i&&cars[j].active&&hypotf(a.position[0]-cars[j].position[0],
            a.position[2]-cars[j].position[2])<10)return false;
    cars[i]=a;
    return true;
}
static inline float street_limit(const MwTrafficCar *a,float x,float y,float z,float limit)
{
    if(fabsf(y-a->position[1])>2.1f)return limit;
    x-=a->position[2];z-=a->position[0];
    float ahead=x*a->forward[2]+z*a->forward[0];
    if(ahead<=0||ahead>32||fabsf(x*a->forward[0]-z*a->forward[2])>2.15f)return limit;
    return fminf(limit,sqrtf(10*fmaxf(0,ahead-5.5f)));
}
#endif
