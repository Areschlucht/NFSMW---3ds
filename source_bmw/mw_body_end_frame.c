#include "mw_body_end_frame.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static bool finite_n(const float *p,unsigned n){if(!p)return false;for(unsigned i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
static float length_squared(const float v[3]){float xy=v[0]*v[0]+v[1]*v[1];return fmaf(v[2],v[2],xy);}
static float length(const float v[3]){return mw_gekko_sqrt_newton1(length_squared(v));}
static void local_vector(const float p[3],const float m[16],float out[3]){
    for(unsigned i=0;i<3;i++){float x=p[0]*m[i*4];x=fmaf(p[1],m[i*4+1],x);out[i]=fmaf(p[2],m[i*4+2],x);}
}
static void world_vector(const float p[3],const float m[16],float out[3]){
    for(unsigned i=0;i<3;i++){float x=p[0]*m[i];x=fmaf(p[1],m[4+i],x);out[i]=fmaf(p[2],m[8+i],x);}
}
bool mw_body_end_drag(MwOriginalRigidBody *state,const MwVehicleBodySpec *spec,const float dim[3],bool *wake){
    if(!state||!spec||!finite_n(dim,3)||!finite_n(spec->drag,3)||!finite_n(spec->angular_drag,3)||!finite_n(state->orientation,16)||!finite_n(state->velocity,3)||!finite_n(state->angular_velocity,3)||!finite_n(state->force,3)||!finite_n(state->torque,3)||state->status>2)return false;
    MwOriginalRigidBody s=*state;bool notified=false;
    if(!(s.flags&2u)){
        if(s.flags&0x800u){
            float local[3],area[3],drag[3],world[3];local_vector(s.angular_velocity,s.orientation,local);
            for(unsigned i=0;i<3;i++){
                unsigned j=(i+1)%3,k=(i+2)%3;
                /* Source orders y/z, x/z, x/y products explicitly. */
                if(i==1){j=0;k=2;}else if(i==2){j=0;k=1;}
                float squared=dim[k]*dim[k];float root=mw_gekko_sqrt_newton1(fmaf(dim[j],dim[j],squared));
                area[i]=dim[i]*(root*4.0f);
            }
            float speed=length(local),factor=speed*(1.225000023841858f*-0.5f);
            for(unsigned i=0;i<3;i++){float v=local[i]*area[i];v=v*spec->angular_drag[i];drag[i]=v*factor;}
            world_vector(drag,s.orientation,world);
            bool event=false;if(!mw_original_rigid_body_add_torque(&s,world,&event))return false;
            notified|=event;
        }
        if(s.flags&0x20u){
            float local[3],drag[3],world[3];local_vector(s.velocity,s.orientation,local);
            float speed=length(local),factor=speed*(1.225000023841858f*-0.5f);
            for(unsigned i=0;i<3;i++){float area=dim[i]*dim[i];area=area*4.0f;float v=local[i]*area;v=v*spec->drag[i];drag[i]=v*factor;}
            world_vector(drag,s.orientation,world);
            /* Original ResolveForce8023510C adds only force, not force at a
             * rounded CG position (which could create a spurious moment). */
            if(s.status!=2){
                s.status=0;s.flags|=0x40u;notified|=!!(s.flags&2u);s.flags&=~2u;
                for(unsigned i=0;i<3;i++)s.force[i]=world[i]+s.force[i];
            }
        }
    }
    if(!finite_n(s.force,3)||!finite_n(s.torque,3))return false;
    *state=s;if(wake)*wake=notified;return true;
}
bool mw_body_should_sleep(const MwOriginalRigidBody *body,float radius,float threshold,unsigned points,bool *sleep){
    if(!body||!sleep||!finite_n(body->velocity,3)||!finite_n(body->angular_velocity,3)||!isfinite(radius)||!isfinite(threshold)||radius<0||threshold<0)return false;
    float linear=length(body->velocity),angular=length(body->angular_velocity);
    float combined=fmaf(angular,radius,linear);
    if(!isfinite(combined))return false;
    *sleep=combined<threshold&&points>2;return true;
}
bool mw_vehicle_body_should_sleep(const MwOriginalRigidBody *body,float radius,float threshold,const MwVehicleBodySleepInput *in,bool *sleep){
    if(!in||!sleep||!isfinite(in->dead_on_wheels)||in->body_contact_count>127||in->suspension_contact_count>4)return false;
    if(in->animating||in->had_object_collision||(in->suspension_present&&in->suspension_contact_count&&in->dead_on_wheels<2.0f)){*sleep=false;return true;}
    unsigned count=in->body_contact_count+(in->suspension_present?in->suspension_contact_count:0);
    return mw_body_should_sleep(body,radius,threshold,count,sleep);
}
