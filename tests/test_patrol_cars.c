#include "mw_police_contact.h"
#include "rockport_street.h"
#include "mw_patrol_cars.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int drive(void *context,DriveState *car,float *height,DriveInput input,float dt)
{
    (void)height;
    if(context)return -1;
    return drive_step(car,input,dt)?1:-1;
}

static int observe(void *context,DriveState *car,float *height,DriveInput input,float dt)
{
    (void)car;(void)height;(void)dt;
    *(DriveInput *)context=input;
    return 1;
}

int main(int argc,char **argv)
{
    assert(argc==2);
    FILE *f=fopen(argv[1],"rb");assert(f&&!fseek(f,0,SEEK_END));
    long length=ftell(f);assert(length>0);rewind(f);
    unsigned char *data=malloc(length);assert(data&&fread(data,1,length,f)==(size_t)length);fclose(f);
    MwTrafficWorld world;assert(mw_traffic_open(&world,data,length));
    const float origin[]={737.40375f,177.28937f,-2388.25342f};
    /* Connected road with enough distance on either side for two patrols. */
    MwTrafficCar grid;
    assert(mw_traffic_start(&world,&grid,103,0,.5f,0,NULL,NULL,NULL));
    DriveState p={.x=grid.position[2]-origin[0],.z=grid.position[0]-origin[2],
        .heading=atan2f(grid.forward[2],grid.forward[0]),.speed=25};
    const float h=grid.position[1]-origin[1],dt=1.f/30;
    MwTrafficCar streets[STREET_COUNT]={0};
    unsigned spawned=0,replaced=0;
    for(unsigned i=0;i<STREET_COUNT;i++){
        if(street_spawn(&world,streets,i,&p,h,origin,0))spawned++;
    }
    assert(spawned>=4);
    for(unsigned i=0;i<STREET_COUNT;i++){
        streets[i].active=false;
        for(unsigned j=1;j<=12;j++)if(street_spawn(&world,streets,i,&p,h,origin,j)){
            assert(mw_traffic_step(&world,&streets[i],.05f,NULL,NULL,NULL)==1);
            street_lane(&streets[i]);replaced++;break;
        }
    }
    printf("Traffic: %u initial, %u replacements\n",spawned,replaced);
    assert(replaced>=4);
    MwTrafficCar straight={.forward={1,0,0}};
    assert(street_limit(&straight,0,0,5,12)==0);
    assert(street_limit(&straight,0,6,5,12)==12);
    assert(street_limit(&straight,3,0,5,12)==12);
    /* Holding deployment blocks patrols and roadblocks together. */
    MwPatrolCars dispatch={.hold_dispatch=true,.spawn_interval=2};
    assert(mw_patrol_cars_step(&dispatch,&world,origin,&p,h,dt,true,true,drive,NULL));
    for(unsigned i=0;i<MW_PATROL_TOTAL;i++)assert(!dispatch.actors[i].active);
    dispatch.hold_dispatch=false;
    assert(mw_patrol_cars_step(&dispatch,&world,origin,&p,h,dt,true,false,drive,NULL));
    assert(dispatch.actors[0].active&&!dispatch.actors[1].active);
    assert(dispatch.dispatch_wait==2);
    dispatch.engaged_mask=1;
    dispatch.actors[0].motion.x=p.x+220;
    assert(mw_patrol_cars_step(&dispatch,&world,origin,&p,h,dt,true,false,drive,NULL));
    assert(dispatch.departed==1&&!dispatch.engaged_mask);
    assert(mw_patrol_cars_step(&dispatch,&world,origin,&p,h,dt,true,false,drive,NULL));
    assert(dispatch.departed==0);
    /* Opposite unseen turns must produce identical steering and trail. */
    MwPatrolCars search={.chasing=true,.searching=true,.last_seen=p,.last_height=h};
    search.actors[0]=(MwPursuitCar){.active=true,.height=h,.motion={.x=p.x,.z=p.z-20}};
    MwPatrolCars mirror=search;
    DriveState left=p,right=p;
    left.x-=30;right.x+=30;
    DriveInput a={0},b={0};
    assert(mw_patrol_cars_step(&search,&world,origin,&left,h,dt,true,true,observe,&a));
    assert(mw_patrol_cars_step(&mirror,&world,origin,&right,h,dt,true,true,observe,&b));
    assert(!search.count&&!mirror.count&&a.steering==b.steering&&a.throttle==b.throttle);
    assert(!search.actors[1].active&&!mirror.actors[1].active);
    MwPatrolCars state={0},before=state;
    assert(!mw_patrol_cars_step(&state,&world,origin,&p,h,NAN,true,true,drive,NULL));
    assert(!memcmp(&state,&before,sizeof state));
    assert(mw_patrol_cars_step(&state,&world,origin,&p,h,dt,false,false,drive,NULL));
    for(unsigned i=0;i<MW_PATROL_UNITS;i++){
        MwPursuitCar a=state.actors[i];printf("Patrol %u spawn %d, %.1f %.1f\n",i,a.active,a.motion.x,a.motion.z);
        assert(a.active&&state.generation[i]==1);
    }
    before=state;
    for(int i=0;i<30;i++)assert(mw_patrol_cars_step(&state,&world,origin,&p,h,dt,false,false,drive,NULL));
    for(unsigned i=0;i<MW_PATROL_UNITS;i++){
        DriveState a=before.actors[i].motion,b=state.actors[i].motion;
        assert(hypotf(a.x-b.x,a.z-b.z)>5);
    }
    assert(mw_patrol_cars_step(&state,&world,origin,&p,h,dt,true,true,drive,NULL));
    for(unsigned i=MW_PATROL_UNITS;i<MW_PATROL_TOTAL;i++){
        MwPursuitCar a=state.actors[i];assert(a.active);
        float dx=a.motion.x-p.x,dz=a.motion.z-p.z;
        assert(dx*sinf(p.heading)+dz*cosf(p.heading)>48);
        DriveState from=a.motion,to=a.motion;
        from.heading=to.heading=a.motion.heading+1.57079633f;
        from.x-=10*sinf(from.heading);from.z-=10*cosf(from.heading);
        to.x+=10*sinf(to.heading);to.z+=10*cosf(to.heading);
        MwPatrolCars isolated={0};isolated.actors[i]=a;
        assert(mw_patrol_cars_hit(&isolated,&from,&to,a.height)==(int)i);
        assert(mw_patrol_cars_hit(&isolated,&from,&to,a.height+5)==-1);
        assert(!mw_patrol_cars_impact(&state,i,3)&&state.actors[i].active);
        assert(state.generation[i]==1);
        assert(mw_patrol_cars_impact(&state,i,25)&&!state.actors[i].active);
    }
    p.speed=0;
    for(unsigned i=0;i<240;i++)
        assert(mw_patrol_cars_step(&state,&world,origin,&p,h,dt,true,false,drive,NULL));
    float nearest=100;
    for(unsigned i=0;i<MW_PATROL_UNITS;i++){
        DriveState a=state.actors[i].motion;
        float d=hypotf(a.x-p.x,a.z-p.z);printf("Arrival %.2f m, speed %.2f\n",d,a.speed);
        if(state.actors[i].active&&d<nearest)nearest=d;
    }
    assert(nearest<8);
    assert(mw_patrol_cars_step(&state,&world,origin,&p,h,dt,false,false,drive,NULL));
    assert(!state.chasing&&!state.count);
    state=(MwPatrolCars){0};
    assert(mw_patrol_cars_step(&state,&world,origin,&p,h,dt,true,true,drive,&state));
    for(int i=0;i<MW_PATROL_TOTAL;i++)assert(!state.actors[i].active);
    /* Player directly above a cop, with the ramp entrance to the right.
       Do not treat the overpass as a close-range stop. */
    state=(MwPatrolCars){.chasing=true,.count=3,.head=2};
    state.actors[0].active=true;
    state.actors[0].height=h;
    state.actors[0].motion=(DriveState){.x=p.x,.z=p.z};
    state.retry[1]=5;
    for(unsigned i=0;i<3;i++){
        state.trail[i][0]=p.x+5+6*i;
        state.trail[i][1]=p.z;
        state.trail[i][2]=h;
    }
    DriveInput observed={0};
    assert(mw_patrol_cars_step(&state,&world,origin,&p,h+10,dt,true,false,observe,&observed));
    assert(observed.steering>0&&observed.throttle>0);
    /* Two controllers targeting the same point must still produce two cars. */
    state=(MwPatrolCars){.chasing=true};
    for(int i=0;i<2;i++){
        state.actors[i]=(MwPursuitCar){.active=true,.height=h,
            .motion={.x=p.x,.z=p.z+12,.speed=17}};
    }
    assert(mw_patrol_cars_step(&state,&world,origin,&p,h,dt,true,false,observe,&observed));
    MwPursuitCar *cars=state.actors;
    assert(cars[0].active&&cars[1].active);
    assert(fabsf(cars[0].motion.x-cars[1].motion.x)>=1.85f);
    assert(cars[0].motion.speed==17&&cars[1].motion.speed==17);
    /* Do not collide through a bridge. */
    cars[1]=cars[0];cars[1].height+=6;
    mw_police_resolve(cars,NULL,2,4,NULL,0);
    assert(cars[0].motion.x==cars[1].motion.x);
    /* Cross completely in one 100 ms tick, without endpoint overlap. */
    MwPursuitCar prior[2]={
        {.active=true,.motion={.z=-3,.speed=60}},
        {.active=true,.motion={.z=3,.speed=-60}}};
    memcpy(cars,prior,sizeof prior);
    cars[0].motion.z=3;cars[1].motion.z=-3;
    mw_police_resolve(cars,prior,2,2,NULL,0);
    assert(cars[1].motion.z-cars[0].motion.z>=4.4f);
    assert(fabsf(cars[0].motion.speed)+fabsf(cars[1].motion.speed)<.001f);
    /* Perpendicular roadblock stays anchored. */
    cars[1].motion=(DriveState){.heading=1.57079633f};
    cars[0].motion=(DriveState){.z=-2.9f,.speed=10};
    mw_police_resolve(cars,NULL,1,2,NULL,0);
    assert(cars[1].motion.z==0&&cars[0].motion.z<=-3.125f);
    /* Native player position is owned by the driving engine. */
    DriveState parked={0};
    cars[0].motion=cars[1].motion=parked;
    mw_police_resolve(cars,NULL,2,2,&parked,0);
    assert(fabsf(cars[0].motion.x)>=1.85f&&fabsf(cars[1].motion.x)>=1.85f);
    assert(cars[0].motion.x*cars[1].motion.x<0&&parked.x==0);
    DriveState reverse={.z=5,.speed=-30},end=reverse;
    MwPursuitCar rear={.active=true};
    float push_x,push_z;
    end.z=-5;
    assert(mw_police_stop(&reverse,&end,0,NULL,&rear,&push_x,&push_z));
    assert(end.z+push_z>=4.4f&&push_x==0);
    assert(!mw_police_stop(&reverse,&end,6,NULL,&rear,&push_x,&push_z));
    end.z=4.4f;
    assert(!mw_police_stop(&end,&reverse,0,NULL,&rear,&push_x,&push_z));
    /* Cross traffic must yield before its lane cursor advances through a
       parked car, but can leave contact or travel on a separate deck. */
    DriveState approach={.x=-3.5f,.heading=1.57079633f},cross=approach;
    cross.x=-2.5f;
    assert(mw_police_stop(&approach,&cross,0,NULL,&rear,&push_x,&push_z));
    assert(push_x<0&&fabsf(push_z)<.001f);
    assert(!mw_police_stop(&cross,&approach,0,NULL,&rear,&push_x,&push_z));
    assert(!mw_police_stop(&approach,&cross,5,NULL,&rear,&push_x,&push_z));
    /* Begin exactly touching. The entry normal must survive a full
       crossing, even when the end position is outside on the far side. */
    reverse.z=4.4f;end.z=-5;
    assert(mw_police_stop(&reverse,&end,0,NULL,&rear,&push_x,&push_z));
    assert(end.z+push_z>=4.3999f);
    MwPursuitCar civilian={.active=true,.motion={.heading=1.57079633f}};
    prior[0]=(MwPursuitCar){.active=true,.motion={.z=-4,.speed=60}};
    cars[0]=prior[0];cars[0].motion.z=2;
    mw_police_resolve_traffic(cars,prior,1,1,NULL,0,&civilian,1);
    assert(cars[0].motion.z<=-3.125f&&fabsf(cars[0].motion.speed)<.001f);
    assert(civilian.motion.z==0&&civilian.motion.speed==0);
    civilian.height=6;
    cars[0]=prior[0];cars[0].motion.z=2;
    mw_police_resolve_traffic(cars,prior,1,1,NULL,0,&civilian,1);
    assert(cars[0].motion.z==2);
    DriveState follower={.z=-15,.speed=20};
    DriveInput gas={.throttle=1};
    assert(mw_police_follow(&follower,0,gas,&civilian,1).throttle==1);
    civilian.height=0;
    DriveInput stopped=mw_police_follow(&follower,0,gas,&civilian,1);
    assert(stopped.brake>0&&stopped.throttle==0);
    civilian.motion=(DriveState){.speed=20};
    assert(mw_police_follow(&follower,0,gas,&civilian,1).throttle==1);
    civilian.motion=(DriveState){.x=3};
    assert(mw_police_follow(&follower,0,gas,&civilian,1).throttle==1);
    free(data);
}
