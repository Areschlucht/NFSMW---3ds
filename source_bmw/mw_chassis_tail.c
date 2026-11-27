#include "mw_chassis_tail.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static float f32(float x){volatile float y=x;return y;}
static bool finite_array(const float *p,unsigned n){if(!p)return false;for(unsigned i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
static void rotate(const float m[16],const float v[3],float out[3]){
    float r[3];for(unsigned i=0;i<3;i++)r[i]=fmaf(m[8+i],v[2],fmaf(m[4+i],v[1],f32(m[i]*v[0])));memcpy(out,r,sizeof(r));
}
static void inverse_rotate(const float m[16],const float v[3],float out[3]){
    float r[3];for(unsigned i=0;i<3;i++)r[i]=fmaf(m[i*4+2],v[2],fmaf(m[i*4+1],v[1],f32(m[i*4]*v[0])));memcpy(out,r,sizeof(r));
}
bool mw_chassis_sleep_commands(const MwChassisSleepInput *in,MwChassisSleepOutput *out){
    if(!in||!out||!finite_array(in->body_matrix,16)||!finite_array(in->local_linear_velocity,3)||!finite_array(in->local_angular_velocity,3)||!finite_array(in->angular_velocity_world,3)||!finite_array(in->force_world,3)||!finite_array(in->torque_world,3)||!isfinite(in->speed)||in->speed<0||!isfinite(in->throttle)||!isfinite(in->brake)||!isfinite(in->handbrake)||in->wheel_count>4||in->contact_count>in->wheel_count)return false;
    MwChassisSleepOutput result={0};
    if(in->common_flags&1u){*out=result;return true;}
    const float *av=in->angular_velocity_world;
    float length=mw_gekko_sqrt_newton1(fmaf(av[2],av[2],f32(f32(av[0]*av[0])+f32(av[1]*av[1]))));
    if(!isfinite(length))return false;
    if(in->speed<.5f&&in->contact_count==in->wheel_count&&f32(in->brake+in->handbrake)>0&&in->throttle==0&&length<.25f&&!in->has_had_collision){
        result.source_result=1;result.damp_present=true;
        result.damp_argument=in->speed<9.999999974752427e-7f?1:f32(1-in->speed);
        result.zero_wheel_mask=(1u<<in->wheel_count)-1u;*out=result;return true;
    }
    if(in->speed<1&&length<.25f&&in->throttle<=0){
        result.source_result=2;result.wrench_present=result.linear_present=result.angular_present=true;
        float linear[3],angular[3],force[3],torque[3];memcpy(linear,in->local_linear_velocity,sizeof(linear));memcpy(angular,in->local_angular_velocity,sizeof(angular));
        inverse_rotate(in->body_matrix,in->force_world,force);inverse_rotate(in->body_matrix,in->torque_world,torque);
        float remaining=f32(1-in->speed);
        linear[0]=f32(linear[0]*in->speed);angular[1]=f32(angular[1]*in->speed);
        force[0]=f32(-force[0]*remaining);torque[1]=f32(-torque[1]*remaining);
        rotate(in->body_matrix,force,result.force);rotate(in->body_matrix,torque,result.torque);
        rotate(in->body_matrix,linear,result.linear_velocity);rotate(in->body_matrix,angular,result.angular_velocity);
    }
    if(!finite_array(result.force,3)||!finite_array(result.torque,3)||!finite_array(result.linear_velocity,3)||!finite_array(result.angular_velocity,3))return false;
    *out=result;return true;
}
bool mw_chassis_body_damp(MwOriginalRigidBody *body,float argument){
    if(!body||!isfinite(argument))return false;
    MwOriginalRigidBody next=*body;float scale=f32(1-argument);
    float *vectors[]={next.velocity,next.angular_velocity,next.force,next.torque};
    for(unsigned v=0;v<4;v++)for(unsigned i=0;i<3;i++){
        vectors[v][i]=f32(vectors[v][i]*scale);
        if(!isfinite(vectors[v][i]))return false;
    }
    *body=next;return true;
}
bool mw_chassis_sleep_apply(const MwChassisSleepInput *input,MwOriginalRigidBody *body,
    float speeds[4],bool *wake_event,MwChassisSleepOutput *output){
    if(!input||!body||!finite_array(speeds,4)||!output)return false;
    MwChassisSleepInput in=*input;
    memcpy(in.force_world,body->force,sizeof(in.force_world));
    memcpy(in.torque_world,body->torque,sizeof(in.torque_world));
    MwChassisSleepOutput commands;
    if(!mw_chassis_sleep_commands(&in,&commands))return false;
    MwOriginalRigidBody next=*body;float next_speeds[4];bool wake=false;
    memcpy(next_speeds,speeds,sizeof(next_speeds));
    if(commands.damp_present&&!mw_chassis_body_damp(&next,commands.damp_argument))return false;
    for(unsigned i=0;i<4;i++)if(commands.zero_wheel_mask&(1u<<i))next_speeds[i]=0;
    if(commands.wrench_present&&!mw_original_rigid_body_add_wrench(&next,commands.force,commands.torque,&wake))return false;
    if(commands.linear_present)memcpy(next.velocity,commands.linear_velocity,sizeof(next.velocity));
    if(commands.angular_present)memcpy(next.angular_velocity,commands.angular_velocity,sizeof(next.angular_velocity));
    *body=next;memcpy(speeds,next_speeds,sizeof(next_speeds));*output=commands;
    if(wake_event)*wake_event=wake;
    return true;
}
/* Source constants 803FB308..803FB318. */
bool mw_chassis_tire_heat(float heat,uint32_t flags,const float *slip,uint32_t count,float dt,float *out){
    if(!out||!isfinite(heat)||!isfinite(dt)||dt<0||count>4||!finite_array(slip,count))return false;
    float next=heat;
    if(flags&1u){
        for(uint32_t i=0;i<count;i++)if(slip[i]>.5f){next=fmaf(dt,.3333333432674408f,heat);if(next>1)next=1;break;}
    }else if(heat>0){next=f32(heat-f32(dt*.1666666716337204f));if(next<0)next=0;}
    if(!isfinite(next))return false;
    *out=next;return true;
}
