#ifndef MW_PATROL_CARS_H
#define MW_PATROL_CARS_H

#include "mw_pursuit.h"
#include "mw_traffic.h"

enum { MW_PATROL_UNITS=2, MW_PATROL_TOTAL=4, MW_PATROL_TRAIL=32 };
typedef struct {
    MwPursuitCar actors[MW_PATROL_TOTAL]; /* moving patrols, then roadblock */
    uint32_t generation[MW_PATROL_TOTAL];
    MwTrafficCar routes[MW_PATROL_UNITS];
    float retry[MW_PATROL_UNITS],reverse[MW_PATROL_UNITS];
    float block_wait,block_age;
    float trail[MW_PATROL_TRAIL][3];
    unsigned head,count;
    bool chasing,searching,hold_dispatch;
    DriveState last_seen;
    float last_height,spawn_interval,dispatch_wait;
    uint32_t engaged_mask,departed;
} MwPatrolCars;

/* Zero-initialize on free roam entry or teleport. Positions and heights in
   viewer coordinates. Call only while simulation advances. chase=false
   retains patrols on the graph while ending the pursuit. Block eligibility
   comes from the caller. No I/O or allocation. */
bool mw_patrol_cars_step(MwPatrolCars *,const MwTrafficWorld *,const float origin[3],
    const DriveState *player,float height,float dt,bool chasing,bool allow_roadblock,
    MwPursuitDrive drive,void *context);

/* Closest swept vehicle contact, or -1. Ignore stacked road decks.
   The owner applies the impulse to its own player physics state. */
int mw_patrol_cars_hit(const MwPatrolCars *,const DriveState *from,const DriveState *to,float height);
/* True when a hard strike removed the obstacle. */
bool mw_patrol_cars_impact(MwPatrolCars *,unsigned actor,float player_speed);
#endif
