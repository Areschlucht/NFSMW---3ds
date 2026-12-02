#include "mw_camera_transition.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static float f32(float value){volatile float result=value;return result;}
static bool finite_vector(const float *v,unsigned n){for(unsigned i=0;i<n;i++)if(!isfinite(v[i]))return false;return true;}
static void transform(const float v[3],float w,const float m[16],float out[3]){
    for(unsigned i=0;i<3;i++){
        float value=f32(v[0]*m[i]);
        value=fmaf(v[1],m[4+i],value);
        value=fmaf(v[2],m[8+i],value);
        out[i]=fmaf(w,m[12+i],value);
    }
}
bool mw_camera_transition_channels(MwOriginalCameraCubic channels[3],
    const float previous_position[3],const float previous_velocity[3],
    const float matrix[16],const float anchor_velocity[3]){
    if(!channels||!previous_position||!previous_velocity||!finite_vector(previous_position,3)||
       !finite_vector(previous_velocity,3)||(matrix&&!finite_vector(matrix,16))||
       (anchor_velocity&&!finite_vector(anchor_velocity,3)))return false;
    for(unsigned i=0;i<3;i++){
        float values[10];memcpy(values,channels+i,sizeof(values));
        if(!finite_vector(values,10))return false;
    }
    MwOriginalCameraCubic next[3];memcpy(next,channels,sizeof(next));
    float position[3],derivative[3],value[3];
    for(unsigned i=0;i<3;i++)position[i]=fmaf(previous_velocity[i],0x1.111112p-5f,previous_position[i]);
    if(matrix){transform(position,1,matrix,value);memcpy(position,value,sizeof(position));}
    for(unsigned i=0;i<3;i++){
        next[i].value=position[i];
        if(position[i]!=next[i].target)next[i].state=2;
        derivative[i]=anchor_velocity?f32(previous_velocity[i]-anchor_velocity[i]):previous_velocity[i];
        derivative[i]=f32(derivative[i]*next[0].duration);
    }
    if(matrix){transform(derivative,0,matrix,value);memcpy(derivative,value,sizeof(derivative));}
    if(!finite_vector(position,3)||!finite_vector(derivative,3))return false;
    for(unsigned i=0;i<3;i++){
        next[i].derivative=derivative[i];
        if(derivative[i]!=next[i].target_derivative)next[i].state=2;
    }
    memcpy(channels,next,sizeof(next));return true;
}
bool mw_camera_transition_fov(MwOriginalCameraCubic *channel,uint16_t prior,uint16_t velocity){
    if(!channel||!isfinite(channel->duration)||!isfinite(channel->target)||!isfinite(channel->target_derivative))return false;
    MwOriginalCameraCubic next=*channel;
    next.value=fmaf((float)velocity,0x1.111112p-5f,(float)prior);
    next.derivative=f32((float)velocity*next.duration);
    if(!isfinite(next.value)||!isfinite(next.derivative))return false;
    if(next.value!=next.target||next.derivative!=next.target_derivative)next.state=2;
    *channel=next;return true;
}
static float square(const float v[3]){return fmaf(v[2],v[2],fmaf(v[0],v[0],f32(v[1]*v[1])));}
static bool normalize(float v[3]){
    float length=mw_gekko_sqrt_newton2(square(v));if(!isfinite(length))return false;
    if(length!=0){float inverse=1/length;for(unsigned i=0;i<3;i++)v[i]=f32(v[i]*inverse);}
    else {v[0]=1;v[1]=v[2]=0;}
    return true;
}
static void snap(MwOriginalCameraCubic *c){c->value=c->target;c->derivative=c->target_derivative;c->state=0;}
bool mw_camera_transition_finish(MwDriveCamera *camera,bool previous,bool *continuity){
    if(!camera||!continuity)return false;
    float delta[3],view[3],desired[3];
    for(unsigned i=0;i<3;i++){
        if(!isfinite(camera->eye[i].value)||!isfinite(camera->eye[i].target)||
           !isfinite(camera->look[i].value)||!isfinite(camera->look[i].target))return false;
        delta[i]=f32(camera->eye[i].target-camera->eye[i].value);
        view[i]=f32(camera->look[i].value-camera->eye[i].value);
        desired[i]=f32(camera->look[i].target-camera->eye[i].target);
    }
    if(!normalize(view)||!normalize(desired))return false;
    bool keep=false;
    if(previous){
        float distance=mw_gekko_sqrt_newton2(square(delta));
        float facing=fmaf(view[2],desired[2],fmaf(view[0],desired[0],f32(view[1]*desired[1])));
        if(!isfinite(distance)||!isfinite(facing))return false;
        keep=distance<=50&&facing>=-.9f;
    }
    MwDriveCamera next=*camera;
    if(keep)next.ignore_snap_seconds=1;
    else {
        for(unsigned i=0;i<3;i++){
            if(!isfinite(next.eye[i].target_derivative)||!isfinite(next.look[i].target_derivative)||
               !isfinite(next.up[i].target)||!isfinite(next.up[i].target_derivative))return false;
            snap(next.eye+i);snap(next.look+i);snap(next.up+i);
        }
        if(!isfinite(next.fov.target)||!isfinite(next.fov.target_derivative))return false;
        snap(&next.fov);
    }
    *camera=next;*continuity=keep;return true;
}
