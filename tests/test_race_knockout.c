#include "mw_race_knockout.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
int main(void){
    /* Bin15: three actual opponents, one knockout per lap, three laps.
       Source selection uses admitted completed laps, not estimated distance. */
    MwRaceKnockoutRacer racers[4]={{.completed_laps=1},{.completed_laps=1},
        {.completed_laps=0},{.completed_laps=0}};
    MwRaceKnockoutInput input={.original_type=3,.opponents=3,.knockouts_per_lap=1,
        .finished_lap=1,.racers=racers,.racer_count=4,.roster_admitted=true};
    MwRaceKnockoutPlan plan;
    assert(mw_race_knockout_plan(&input,&plan)&&plan.threshold==3&&plan.completed_count==2&&!plan.count);
    racers[2].completed_laps=1;
    assert(mw_race_knockout_plan(&input,&plan)&&plan.count==1&&plan.racer_indices[0]==3);
    racers[3].knocked_out=true;input.finished_lap=2;
    racers[0].completed_laps=2;racers[1].completed_laps=2;
    assert(mw_race_knockout_plan(&input,&plan)&&plan.threshold==2&&plan.count==1&&plan.racer_indices[0]==2);
    racers[2].knocked_out=true;input.finished_lap=3;racers[0].completed_laps=3;
    assert(mw_race_knockout_plan(&input,&plan)&&plan.threshold==1&&plan.count==1&&plan.racer_indices[0]==1);
    /* Equality is intentional: a stale notification cannot eliminate racers
       merely because more than the threshold have already crossed. */
    racers[1].completed_laps=3;
    assert(mw_race_knockout_plan(&input,&plan)&&plan.completed_count==2&&!plan.count);
    input.original_type=1;assert(mw_race_knockout_plan(&input,&plan)&&!plan.count);
    MwRaceKnockoutPlan unchanged;memset(&plan,0xa5,sizeof(plan));unchanged=plan;
    input.roster_admitted=false;assert(!mw_race_knockout_plan(&input,&plan));
    assert(!memcmp(&unchanged,&plan,sizeof(plan)));
    input.roster_admitted=true;input.racer_count=17;
    assert(!mw_race_knockout_plan(&input,&plan)&&!memcmp(&unchanged,&plan,sizeof(plan)));

    MwRaceKnockoutRacer driver={.timers={{1,2,1},{3,4,0},{5,6,4}}};
    const float now[3]={10,20,30};bool ranks=false;
    assert(mw_race_knockout_apply(&driver,now,&ranks)&&ranks&&driver.knocked_out);
    assert(driver.timers[0].total_time==11&&driver.timers[1].total_time==4&&driver.timers[2].total_time==31);
    for(unsigned i=0;i<3;i++)assert(!driver.timers[i].running);
    driver.finished_racing=true;MwRaceKnockoutRacer old=driver;
    assert(mw_race_knockout_apply(&driver,now,&ranks)&&!ranks&&!memcmp(&old,&driver,sizeof(driver)));
    driver.finished_racing=false;driver.knocked_out=false;driver.timers[0].running=1;old=driver;
    const float invalid[3]={10,NAN,30};ranks=true;
    assert(!mw_race_knockout_apply(&driver,invalid,&ranks)&&ranks&&!memcmp(&old,&driver,sizeof(driver)));
    puts("source lap knockout thresholds/order, timer stop and atomic admission: PASS");
    return 0;
}
