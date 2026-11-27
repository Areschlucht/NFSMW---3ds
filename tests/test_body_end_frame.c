#include "mw_body_end_frame.h"
#include <assert.h>
#include <math.h>
#include <string.h>
int main(void){
    MwOriginalRigidBody body={.inverse_mass=1,.flags=0x20};
    body.quaternion[3]=1;for(unsigned i=0;i<4;i++)body.orientation[i*5]=body.world_inverse_inertia[i*5]=1;
    body.inertia[0]=body.inertia[1]=body.inertia[2]=1;
    body.velocity[0]=2;MwVehicleBodySpec spec={0};spec.drag[0]=spec.drag[1]=spec.drag[2]=1;
    const float dims[3]={1,1,1};bool woke=true;
    assert(mw_body_end_drag(&body,&spec,dims,&woke)&&!woke);
    assert(fabsf(body.force[0]+9.8f)<.00001f&&body.force[1]==0&&body.force[2]==0);
    assert(body.flags&0x40);
    MwOriginalRigidBody before=body;body.flags|=2;before=body;
    assert(mw_body_end_drag(&body,&spec,dims,&woke)&&!memcmp(&before,&body,sizeof(body))&&!woke);
    body.flags=0x820;body.status=2;before=body;
    assert(mw_body_end_drag(&body,&spec,dims,&woke)&&!memcmp(&before,&body,sizeof(body)));
    body.status=0;body.velocity[0]=1;bool sleep=true;
    assert(mw_body_should_sleep(&body,1,1,4,&sleep)&&!sleep);
    assert(mw_body_should_sleep(&body,1,1.0001f,4,&sleep)&&sleep);
    assert(mw_body_should_sleep(&body,1,1.0001f,2,&sleep)&&!sleep);
    memset(body.velocity,0,sizeof(body.velocity));
    MwVehicleBodySleepInput input={.suspension_present=true,.suspension_contact_count=4,.dead_on_wheels=1.999f};
    assert(mw_vehicle_body_should_sleep(&body,1,.1f,&input,&sleep)&&!sleep);
    input.dead_on_wheels=2;assert(mw_vehicle_body_should_sleep(&body,1,.1f,&input,&sleep)&&sleep);
    input.animating=true;assert(mw_vehicle_body_should_sleep(&body,1,.1f,&input,&sleep)&&!sleep);
    input.animating=false;input.had_object_collision=true;assert(mw_vehicle_body_should_sleep(&body,1,.1f,&input,&sleep)&&!sleep);
    float invalid[3]={NAN,1,1};before=body;
    assert(!mw_body_end_drag(&body,&spec,invalid,&woke)&&!memcmp(&before,&body,sizeof(body)));
    return 0;
}
