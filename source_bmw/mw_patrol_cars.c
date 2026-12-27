#include <string.h>
#include "mw_police_contact.h"
#include "mw_patrol_cars.h"
#include <math.h>

/* Port policy for the supplied traffic graph. No graph-wide planning or
   scene queries in the renderer. The same drive callback used by the race
   actors verifies ground and wall contact for pursuit movement. */
static float dist2(const DriveState *a,const DriveState *b)
{
    float x=a->x-b->x,z=a->z-b->z;
    return x*x+z*z;
}
static float clamp(float x,float low,float high)
{
    return fmaxf(low,fminf(x,high));
}
static bool valid(const DriveState *s)
{
    return s&&isfinite(s->x)&&isfinite(s->z)&&isfinite(s->heading)&&isfinite(s->speed);
}
static bool nearest(const MwTrafficWorld *w,const float o[3],const DriveState *p,float h,
                    MwTrafficCar *route)
{
    float q[3]={p->z+o[2],h+o[1],p->x+o[0]},u;
    uint16_t segment;
    if(!mw_traffic_nearest(w,q,24,&segment,&u,NULL,NULL,NULL)||
       !mw_traffic_start(w,route,segment,0,u,0,NULL,NULL,NULL)||
       fabsf(route->position[1]-q[1])>5)return false;
    if(route->forward[0]*cosf(p->heading)+route->forward[2]*sinf(p->heading)<0)
        return mw_traffic_start(w,route,segment,1,1-u,0,NULL,NULL,NULL);
    return true;
}

/* Advance in short intervals, following connected roads instead of projecting
   a straight line through buildings or onto a different deck. */
static bool along(const MwTrafficWorld *w,MwTrafficCar *c,float meters)
{
    for(unsigned n=0;n<20&&meters>0;n++){
        float part=fminf(meters,8);
        c->speed=part*10;
        if(mw_traffic_step(w,c,.1f,NULL,NULL,NULL)!=1)return false;
        meters-=part;
    }
    return meters<=0;
}
static MwPursuitCar pose(const MwTrafficCar *path,const float o[3],float lane)
{
    float yaw=atan2f(path->forward[2],path->forward[0]);
    MwPursuitCar actor={.active=true,.height=path->position[1]-o[1]};
    actor.motion=(DriveState){.x=path->position[2]-o[0]+lane*cosf(yaw),
        .z=path->position[0]-o[2]-lane*sinf(yaw),.heading=yaw};
    return actor;
}
static bool check_ground(MwPursuitCar *a,MwPursuitDrive drive,void *ctx)
{
    /* A stationary streamed_drive_step skips the actual surface query. */
    DriveState probe=a->motion;
    probe.speed=1;
    return drive(ctx,&probe,&a->height,(DriveInput){0},.01f)>0&&isfinite(a->height);
}
static bool dispatch(MwPatrolCars *s,unsigned i,const MwTrafficWorld *w,const float o[3],
                     const DriveState *p,float h,MwPursuitDrive drive,void *ctx)
{
    MwTrafficCar route;
    if(!nearest(w,o,p,h,&route))return false;
    /* The lead patrol cruises into view. Reinforcements arrive from behind. */
    bool behind=i==1||s->chasing;
    if(behind&&!mw_traffic_start(w,&route,route.segment,!route.direction,1-route.u,0,NULL,NULL,NULL))return false;
    if(!along(w,&route,i?68:98))return false;
    if(!mw_traffic_start(w,&route,route.segment,!route.direction,1-route.u,12,NULL,NULL,NULL))return false;
    MwPursuitCar actor=pose(&route,o,1.55f);
    if(dist2(&actor.motion,p)<45*45||!check_ground(&actor,drive,ctx))return false;
    actor.motion.speed=route.speed;
    ++s->generation[i];
    s->actors[i]=actor;s->routes[i]=route;s->reverse[i]=0;
    return true;
}
static bool block(MwPatrolCars *s,const MwTrafficWorld *w,const float o[3],
                  const DriveState *p,float h,MwPursuitDrive drive,void *ctx)
{
    MwTrafficCar route;
    if(!nearest(w,o,p,h,&route)||!along(w,&route,clamp(p->speed*3.25f,90,140)))return false;
    MwPursuitCar pair[2];
    for(unsigned j=0;j<2;j++){
        pair[j]=pose(&route,o,j?2.45f:-2.45f);
        DriveState *a=&pair[j].motion;
        float forward=(a->x-p->x)*sinf(p->heading)+(a->z-p->z)*cosf(p->heading);
        if(forward<48||dist2(a,p)<65*65)return false;
        a->heading+=j?1.57079633f:-1.57079633f;
        if(!check_ground(pair+j,drive,ctx))return false;
    }
    for(unsigned i=MW_PATROL_UNITS;i<MW_PATROL_TOTAL;i++)++s->generation[i];
    s->actors[MW_PATROL_UNITS]=pair[0];s->actors[MW_PATROL_UNITS+1]=pair[1];
    s->block_age=0;
    return true;
}
static void chase_target(const MwPatrolCars *s,const DriveState *cop,float height,const DriveState *p,float player_height,float *x,float *z)
{
    /* Follow the player's recent turns. Prefer the newer path across a
       self-intersection. Aim at the car itself inside the arrest zone. */
    float best=fabsf(height-player_height)<5.f?dist2(cop,p):INFINITY;
    *x=p->x;*z=p->z;
    if(best<12*12)return;
    for(unsigned j=0;j<s->count;j++){
        unsigned k=(s->head+MW_PATROL_TRAIL-j)%MW_PATROL_TRAIL;
        /* A nearer point on the overpass is not a shortcut from below. */
        if(fabsf(s->trail[k][2]-height)>=5.f)continue;
        float dx=s->trail[k][0]-cop->x,dz=s->trail[k][1]-cop->z;
        if(dx*dx+dz*dz<best){
            best=dx*dx+dz*dz;
            unsigned lead=cop->speed>24?4:2;
            while(lead && (lead>j || fabsf(s->trail[(k+lead)%MW_PATROL_TRAIL][2]-height)>=5.f))lead--;
            if(j==lead && fabsf(height-player_height)<5.f){*x=p->x;*z=p->z;}
            else{k=(k+lead)%MW_PATROL_TRAIL;*x=s->trail[k][0];*z=s->trail[k][1];}
        }
    }
}
static void move(MwPatrolCars *s,unsigned i,const MwTrafficWorld *w,const float o[3],
                 const DriveState *p,float player_height,float dt,MwPursuitDrive drive,void *ctx)
{
    MwPursuitCar *actor=s->actors+i;
    DriveState car=actor->motion;
    float height=actor->height,x,z,wanted=12;
    if(s->chasing){
        chase_target(s,&car,height,p,player_height,&x,&z);
        float gap=hypotf(sqrtf(dist2(&car,p)),height-player_height);
        /* Split the approach while both units have a direct path. Avoid
           cutting corners by keeping the original trail target on bends. */
        const MwPursuitCar *partner=s->actors+(1-i);
        if(partner->active && gap<24 && x==p->x && z==p->z &&
           fabsf(height-player_height)<2.1f && fabsf(partner->height-height)<2.1f){
            float lane=(i?1.f:-1.f)*fminf(1.6f,gap*.22f);
            x+=cosf(p->heading)*lane;z-=sinf(p->heading)*lane;
        }
        wanted=clamp(fmaxf(p->speed,0)+11,0,60);
        float stopping=sqrtf(24*fmaxf(0,gap-4.5f)+p->speed*p->speed);
        wanted=fminf(wanted,stopping);
        if(gap<4.6f)wanted=0;
    }else{
        MwTrafficCar *route=s->routes+i;
        if(!route->active&&!nearest(w,o,&car,height,route)){
            actor->active=false;s->retry[i]=4;return;
        }
        MwPursuitCar target=pose(route,o,1.55f);
        if(dist2(&target.motion,&car)<9*9){
            if(!along(w,route,8)){
                actor->active=false;s->retry[i]=4;return;
            }
            target=pose(route,o,1.55f);
        }
        x=target.motion.x;z=target.motion.z;
    }
    float angle=remainderf(atan2f(x-car.x,z-car.z)-car.heading,6.28318531f);
    wanted=fminf(wanted,7+2/fmaxf(.02f,fabsf(angle)));
    DriveInput input={.throttle=clamp((wanted-car.speed)*.5f,0,1),
        .brake=clamp((car.speed-wanted)*.4f,0,1),.steering=clamp(2*angle,-1,1)};
    if(s->reverse[i]>0){
        input=(DriveInput){.throttle=-1,.steering=angle<0?1:-1};
        s->reverse[i]-=dt;
    }
    int ok=drive(ctx,&car,&height,input,dt);
    if(ok<=0||!valid(&car)||!isfinite(height)){
        actor->motion.speed=actor->motion.lateral_speed=0;
        if(input.throttle>=0)s->reverse[i]=.85f;
        return;
    }
    actor->motion=car;actor->height=height;
}
bool mw_patrol_cars_step(MwPatrolCars *s,const MwTrafficWorld *w,const float o[3],
    const DriveState *p,float h,float dt,bool chasing,bool allow_roadblock,MwPursuitDrive drive,void *ctx)
{
    if(!s||!w||!w->data||!o||!valid(p)||!isfinite(h)||!(dt>0&&dt<=.1f)||!drive||
        !isfinite(o[0])||!isfinite(o[1])||!isfinite(o[2])||s->head>=MW_PATROL_TRAIL||s->count>MW_PATROL_TRAIL)return false;
    MwPursuitCar prior[MW_PATROL_TOTAL];memcpy(prior,s->actors,sizeof prior);
    if(s->chasing&&!chasing){
        for(unsigned i=0;i<MW_PATROL_UNITS;i++){
            s->routes[i].active=false;
            s->retry[i]=25; /* Avoid dispatching new patrols during escape. */
        }
    }
    s->departed=0;
    s->dispatch_wait=fmaxf(0,s->dispatch_wait-dt);
    /* Keep distance-based retirement relative to the real player, but
       never feed unseen turns, heading or speed into patrol steering. */
    if(!s->searching||!s->chasing){
        s->last_seen=*p;s->last_height=h;
    }
    DriveState target=s->last_seen;
    if(s->searching)target.speed=target.lateral_speed=0;
    s->chasing=chasing;
    if(!chasing)s->count=0;
    else if(!s->searching){
        float dx=p->x-s->trail[s->head][0],dz=p->z-s->trail[s->head][1];
        if(!s->count||dx*dx+dz*dz>25){
            s->head=(s->head+1)%MW_PATROL_TRAIL;
            s->trail[s->head][0]=p->x;s->trail[s->head][1]=p->z;s->trail[s->head][2]=h;
            if(s->count<MW_PATROL_TRAIL)s->count++;
        }
    }
    for(unsigned i=0;i<MW_PATROL_UNITS;i++){
        MwPursuitCar *a=s->actors+i;
        s->retry[i]=fmaxf(0,s->retry[i]-dt);
        if(a->active&&dist2(&a->motion,p)>215*215){
            if(chasing&&(s->engaged_mask&(1u<<i)))s->departed++;
            s->engaged_mask&=~(1u<<i);
            a->active=false;
            s->retry[i]=fmaxf(s->retry[i],chasing?s->spawn_interval:1);
        }
        if(!a->active&&!s->retry[i]&&!s->hold_dispatch&&!s->searching&&!s->dispatch_wait){
            if(!dispatch(s,i,w,o,p,h,drive,ctx))s->retry[i]=2;
            else if(chasing)s->dispatch_wait=s->spawn_interval;
        }
        if(a->active)move(s,i,w,o,&target,s->last_height,dt,drive,ctx);
    }
    bool present=false;
    for(unsigned i=MW_PATROL_UNITS;i<MW_PATROL_TOTAL;i++){
        MwPursuitCar *a=s->actors+i;
        if(!a->active)continue;
        float d2=dist2(&a->motion,p);
        if(d2>220*220||((!chasing||s->block_age>20)&&d2>90*90))a->active=false;
        else present=true;
    }
    s->block_age+=dt;
    s->block_wait=fmaxf(0,s->block_wait-dt);
    if(chasing&&!s->searching&&!s->hold_dispatch&&allow_roadblock&&!present&&!s->block_wait&&p->speed>8)
        s->block_wait=block(s,w,o,p,h,drive,ctx)?18:2;
    mw_police_resolve(s->actors,prior,MW_PATROL_UNITS,MW_PATROL_TOTAL,NULL,0);
    return true;
}

/* Sweep a player-sized footprint in each police car's local axes. */
static bool clip(float x,float delta,float half,float *entry,float *exit)
{
    if(fabsf(delta)<.00001f)return fabsf(x)<=half;
    float a=(-half-x)/delta,b=(half-x)/delta;
    *entry=fmaxf(*entry,fminf(a,b));*exit=fminf(*exit,fmaxf(a,b));
    return *entry<=*exit;
}
int mw_patrol_cars_hit(const MwPatrolCars *s,const DriveState *from,const DriveState *to,float height)
{
    if(!s||!valid(from)||!valid(to)||!isfinite(height))return -1;
    int first=-1;float best=2;
    for(int i=0;i<MW_PATROL_TOTAL;i++){
        const MwPursuitCar *a=s->actors+i;
        if(!a->active||!valid(&a->motion)||!(fabsf(height-a->height)<2.1f))continue;
        float dx=from->x-a->motion.x,dz=from->z-a->motion.z;
        float vx=to->x-from->x,vz=to->z-from->z;
        float f=sinf(a->motion.heading),c=cosf(a->motion.heading);
        float x=dx*c-dz*f,z=dx*f+dz*c,u=vx*c-vz*f,v=vx*f+vz*c;
        float entry=0,exit=1;
        float across=fabsf(sinf(to->heading-a->motion.heading));
        float half_x=1.85f+1.15f*across,half_z=4.4f-1.15f*across;
        if(fabsf(x)<=half_x&&fabsf(z)<=half_z&&x*u+z*v>0)continue;
        if(clip(x,u,half_x,&entry,&exit)&&clip(z,v,half_z,&entry,&exit)&&entry<best){
            first=i;best=entry;
        }
    }
    return first;
}
bool mw_patrol_cars_impact(MwPatrolCars *s,unsigned i,float speed)
{
    if(!s||i>=MW_PATROL_TOTAL||!s->actors[i].active||!isfinite(speed))return false;
    MwPursuitCar *actor=s->actors+i;
    if(fabsf(speed)>=18){
        actor->active=false;
        if(i<MW_PATROL_UNITS)s->retry[i]=12;
        return true;
    }
    actor->motion.speed=actor->motion.lateral_speed=0;
    return false;
}
