#include "mw_original_race_ai.h"
#include <assert.h>
#include <math.h>
#include <string.h>
typedef struct {unsigned calls;bool fail_advance;} SeekWorld;
static bool update_roads(void *p){SeekWorld *w=p;assert(w->calls++==0);return true;}
static bool clone_nav(void *p,const MwOriginalRaceAISeekConfig *c,bool *valid){
    SeekWorld *w=p;assert(w->calls++==1);assert(c->lane_type==3&&c->race_filter&&!c->cop_filter);*valid=true;return true;
}
static bool path_type(void *p,uint32_t type){SeekWorld *w=p;assert(w->calls++==2&&type==0);return true;}
static bool nav_type(void *p,uint32_t type){SeekWorld *w=p;assert(w->calls++==3&&type==2);return true;}
static bool advance_nav(void *p,float distance,const float direction[3],float seconds,float position[3]){
    SeekWorld *w=p;assert(w->calls++==4);assert(distance==86&&direction[0]==0&&direction[1]==0&&direction[2]==0&&seconds==0);
    if(w->fail_advance)return false;
    position[0]=4;position[1]=5;position[2]=6;return true;
}
static void destroy_nav(void *p){SeekWorld *w=p;assert(w->calls++==5);}
typedef struct {uint32_t gear,shifts;} Transmission;
static bool shift_gear(void *p,uint32_t gear){Transmission *t=p;t->gear=gear;t->shifts++;return true;}
static bool query_gear(void *p,bool *reverse,uint32_t *gear){Transmission *t=p;*gear=t->gear;*reverse=t->gear==0;return true;}
int main(void){
    float maximum,turns;
    assert(mw_original_race_ai_suspension_steering(0,.5f,1,&maximum,&turns)&&maximum==22.5f&&turns==.0625f);
    assert(mw_original_race_ai_suspension_steering(1,.6f,-1,&maximum,&turns)&&maximum==45&&turns==-.125f);
    MwOriginalRaceAISteeringState state;
    assert(mw_original_race_ai_steering_init(&state,false));
    MwOriginalRaceAISteeringInput input={.destination={10,0,100},.forward={0,0,1},
        .linear_velocity={1,0,5},.desired_speed=10,.speed_xz=5,.current_speed=5,
        .maximum_steering=.075f,.seconds=1.f/60,.drive_flags=1,.source_tick=100,
        .input_present=true,.suspension_present=true,.collision_body_present=true};
    /* A late adaptive-controller rejection must roll back already-computed
       body/heading histories and preserve the output command buffer. */
    state.adaptive.parameters.time_slice=0;
    MwOriginalRaceAISteeringState before=state;
    MwOriginalRaceAISteeringOutput out={.destination={123,456,789}},before_out=out;
    assert(!mw_original_race_ai_steering_step(&state,&input,&out));
    assert(!memcmp(&state,&before,sizeof(state))&&!memcmp(&out,&before_out,sizeof(out)));
    state.adaptive.parameters.time_slice=.1f;
    assert(mw_original_race_ai_steering_step(&state,&input,&out));
    assert(state.body.times.count==1&&state.heading.times.count==1);
    assert(out.controls.count==3&&out.controls.commands[2].kind==MW_ORIGINAL_AI_STEERING);
    assert(out.steering_behind_present&&!out.steering_behind);
    /* A gated source call emits no controls and does not advance histories. */
    before=state;input.drive_flags=0;
    assert(mw_original_race_ai_steering_step(&state,&input,&out));
    assert(!out.controls.count&&!memcmp(&state,&before,sizeof(state)));
    MwOriginalRaceAIPidState gas;
    assert(mw_original_race_ai_pid_init(&gas));
    MwOriginalRaceAIPidInput gi={.controls={.drive_flags=2,.input_present=true,
        .desired_speed=10,.current_speed=0},.seconds=1.f/60,.is_staging=true};
    MwOriginalRaceAIGasBrakeOutput go;
    assert(mw_original_race_ai_pid_gas_brake(&gas,&gi,&go));
    assert(go.count==6&&go.commands[4].value==.8f&&go.commands[5].value==0);
    assert(gas.times.count==0&&gas.previous_desired_speed==10);
    SeekWorld world={0};MwOriginalRaceAISeekHooks hooks={update_roads,clone_nav,path_type,nav_type,advance_nav,destroy_nav,&world};
    MwOriginalRaceAISeekState seek={.position={1,2,3}};
    MwOriginalRaceAISeekInput si={.source_clock=.2f,.world_velocity={0,0,10},
        .perpetrator_is_racing=true,.source_racer_filter_enabled=true};
    bool refreshed=true;
    assert(mw_original_race_ai_seek(&seek,&si,&hooks,&refreshed)&&!refreshed&&world.calls==1);
    world.calls=0;si.source_clock=1;
    assert(mw_original_race_ai_seek(&seek,&si,&hooks,&refreshed)&&refreshed&&world.calls==6);
    assert(seek.last_update==1&&seek.position[2]==6);
    MwOriginalRaceAISeekState before_seek=seek;world.calls=0;world.fail_advance=true;si.source_clock=2;
    assert(!mw_original_race_ai_seek(&seek,&si,&hooks,&refreshed)&&world.calls==6);
    assert(!memcmp(&seek,&before_seek,sizeof(seek))&&refreshed);
    MwOriginalRaceAIDriverState driver;MwOriginalRaceAIControls initial_controls={0};
    assert(mw_original_race_ai_driver_init(&driver,false,&initial_controls,false,false));
    MwOriginalRaceAISteeringInput di=input;di.drive_flags=7;di.driver_class=3;
    di.destination[0]=0;di.destination[2]=-100;di.current_speed=0;di.speed_xz=0;di.transmission_present=true;
    Transmission transmission={.gear=2};MwOriginalRaceAIDriverHooks dh={shift_gear,query_gear,&transmission};
    driver.steering.adaptive.parameters.time_slice=0;
    MwOriginalRaceAIDriverState before_driver=driver;MwOriginalRaceAIDriverOutput dout={0},before_dout=dout;
    assert(!mw_original_race_ai_driver_step(&driver,&di,false,&dh,&dout));
    assert(!memcmp(&driver,&before_driver,sizeof(driver))&&!memcmp(&dout,&before_dout,sizeof(dout)));
    assert(transmission.shifts==1&&transmission.gear==0);
    /* The outer world transaction owns and rolls back this external trial. */
    transmission=(Transmission){.gear=2};driver.steering.adaptive.parameters.time_slice=.1f;
    assert(mw_original_race_ai_driver_step(&driver,&di,false,&dh,&dout));
    assert(transmission.gear==0&&driver.reversing_speed&&driver.controls.gas==1&&driver.controls.brake==0);
    return 0;
}
