#include "mw_camera_transition.h"
#include <assert.h>
#include <math.h>
#include <string.h>
int main(void){
    MwOriginalCameraCubic channels[3]={{0}};
    for(unsigned i=0;i<3;i++){channels[i].duration=(float)i+2;channels[i].mode=1;channels[i].target=10;channels[i].target_derivative=20;}
    float position[3]={1,2,3},velocity[3]={30,60,90},anchor[3]={10,20,30};
    float m[16]={1,0,0,0,0,1,0,0,0,0,1,0,100,200,300,1};
    assert(mw_camera_transition_channels(channels,position,velocity,m,anchor));
    assert(channels[0].value==102&&channels[1].value==204&&channels[2].value==306);
    assert(channels[0].derivative==40&&channels[1].derivative==80&&channels[2].derivative==120);
    for(unsigned i=0;i<3;i++)assert(channels[i].state==2&&channels[i].target==10&&channels[i].target_derivative==20);
    MwOriginalCameraCubic saved[3];memcpy(saved,channels,sizeof(saved));m[0]=NAN;
    assert(!mw_camera_transition_channels(channels,position,velocity,m,anchor));
    assert(!memcmp(saved,channels,sizeof(saved)));m[0]=1;
    position[0]=INFINITY;assert(!mw_camera_transition_channels(channels,position,velocity,NULL,NULL));
    assert(!memcmp(saved,channels,sizeof(saved)));
    MwOriginalCameraCubic fov={.duration=.25f,.target=20,.target_derivative=5};
    assert(mw_camera_transition_fov(&fov,1000,30));
    assert(fov.value==1001&&fov.derivative==7.5f&&fov.state==2);
    MwDriveCamera c={0};
    c.look[0].value=1;c.look[0].target=51;c.eye[0].target=50;c.forward[0].value=123;
    bool keep=false;assert(mw_camera_transition_finish(&c,true,&keep)&&keep&&c.ignore_snap_seconds==1);
    assert(c.eye[0].value==0&&c.forward[0].value==123);
    c.ignore_snap_seconds=0;c.eye[0].target=50.001f;c.look[0].target=51.001f;
    c.eye[0].state=2;c.up[0].target=4;c.fov.target=100;c.fov.target_derivative=3;
    assert(mw_camera_transition_finish(&c,true,&keep)&&!keep);
    assert(c.eye[0].value==c.eye[0].target&&c.eye[0].state==0&&c.up[0].value==4&&c.fov.value==100&&c.fov.derivative==3);
    assert(c.forward[0].value==123);
    c.eye[0].value=0;c.eye[0].target=0;c.look[0].value=1;c.look[0].target=-1;
    assert(mw_camera_transition_finish(&c,true,&keep)&&!keep);
    c.eye[0].value=0;c.eye[0].target=1;c.look[0].value=1;c.look[0].target=2;
    assert(mw_camera_transition_finish(&c,false,&keep)&&!keep&&c.eye[0].value==1);
    MwDriveCamera copy=c;c.eye[0].value=NAN;copy=c;keep=true;
    assert(!mw_camera_transition_finish(&c,true,&keep)&&keep&&!memcmp(&copy,&c,sizeof(c)));
    return 0;
}
