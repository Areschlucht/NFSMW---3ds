#include "mw_chassis_tail.h"
#include <assert.h>
#include <math.h>
#include <string.h>
int main(void){
    MwOriginalRigidBody body={.inverse_mass=.001f,.flags=2};
    body.quaternion[3]=1;
    for(unsigned i=0;i<4;i++)body.orientation[i*5]=body.world_inverse_inertia[i*5]=1;
    body.inertia[0]=body.inertia[1]=body.inertia[2]=1000;
    MwChassisJumpInput jump={.ground_plane={0,1,0,-3},.mass=1000,.speed=10,
        .seconds=1.f/60,.collision_body_present=true};
    memcpy(jump.body_matrix,body.orientation,sizeof(jump.body_matrix));
    memcpy(jump.inertia,body.inertia,sizeof(jump.inertia));
    MwChassisSleepInput sleep={.wheel_count=4,.speed=10};
    memcpy(sleep.body_matrix,body.orientation,sizeof(sleep.body_matrix));
    MwChassisTailState state={0};MwChassisTailOutput out={0};
    float slip[4]={0},speeds[4]={1,2,3,4};
    assert(mw_chassis_tail_apply(&state,&jump,&sleep,slip,&body,speeds,&out));
    assert(state.jump.jump_time==jump.seconds&&state.jump.jump_altitude==3);
    assert(body.force[1]==-3000&&out.jump.wrench_present&&out.wake_event);
    assert((body.flags&2)==0&&(body.flags&0x40)!=0&&speeds[3]==4);
    /* Rejection after heat/jump calculation and during actual body Resolve
       must not leak changed persistent timers, body, wheels or output. */
    body.inverse_mass=NAN;MwOriginalRigidBody before_body=body;
    MwChassisTailState before_state=state;MwChassisTailOutput before_out=out;
    float before_speeds[4];memcpy(before_speeds,speeds,sizeof(speeds));
    assert(!mw_chassis_tail_apply(&state,&jump,&sleep,slip,&body,speeds,&out));
    assert(!memcmp(&body,&before_body,sizeof(body))&&!memcmp(&state,&before_state,sizeof(state)));
    assert(!memcmp(&out,&before_out,sizeof(out))&&!memcmp(speeds,before_speeds,sizeof(speeds)));
    /* Grounded source phase resets both chassis jump accumulators. */
    body.inverse_mass=.001f;jump.contact_count=sleep.contact_count=4;
    jump.is_in_ground_contact=true;
    assert(mw_chassis_tail_apply(&state,&jump,&sleep,slip,&body,speeds,&out));
    assert(state.jump.jump_time==0&&state.jump.jump_altitude==0&&!out.jump.wrench_present);
    return 0;
}
