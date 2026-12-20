#include "mw_nis_vehicle_consumer.h"
#include "mw_opening_cinema.h"
#include "mw_nis_pose.h"
#include "mw_ai_adaptive_pid.h"
#include "mw_original_player_input.h"
#include "mw_physics_contact.h"
#include <math.h>
#include <string.h>
static float f32(float x){volatile float y=x;return y;}
static bool finite_values(const float *p,unsigned n){if(!p)return false;for(unsigned i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
static float clamp(float x,float low,float high){return x<low?low:x>high?high:x;}
static void multiply(const float a[16],const float b[16],float o[16]){
    float t[16];for(unsigned i=0;i<4;i++)for(unsigned j=0;j<4;j++){
        float x=f32(a[i*4+1]*b[4+j]);x=fmaf(a[i*4],b[j],x);
        x=fmaf(a[i*4+2],b[8+j],x);t[i*4+j]=fmaf(a[i*4+3],b[12+j],x);
    }memcpy(o,t,sizeof(t));
}
static void inverse_rigid(float m[16]){
    float a=m[1],b=m[2],c=m[6],d=m[4],e=m[8],f=m[9];
    m[4]=a;m[8]=b;m[1]=d;m[2]=e;m[6]=f;m[9]=c;
    float x=-m[12],y=m[13],z=m[14];
    m[12]=f32(fmaf(x,m[0],-f32(y*m[4]))-f32(z*m[8]));
    m[13]=f32(fmaf(x,d,-f32(y*m[5]))-f32(z*c));
    m[14]=f32(fmaf(x,e,-f32(y*f))-f32(z*m[10]));
}
static bool rotate(float m[16],float turns,bool zaxis){
    float s,c;if(!mw_player_source_sincos(f32(turns*6.2831854820251465f),&s,&c))return false;
    for(unsigned i=0;i<4;i++){
        unsigned a=i*4+(zaxis?0:1),b=a+1;float x=m[a],y=m[b];
        m[a]=fmaf(x,c,-f32(y*s));m[b]=fmaf(x,s,f32(y*c));
    }return true;
}
bool mw_nis_vehicle_consumer_init(MwNisVehicleConsumer *s,float degrees){
    if(!s||!isfinite(degrees))return false;
    *s=(MwNisVehicleConsumer){.constraint_angle_degrees=clamp(degrees,0,80)};return true;
}
bool mw_nis_vehicle_constraint(MwNisVehicleConsumer *s,float degrees){
    if(!s||!isfinite(degrees))return false;
    s->constraint_angle_degrees=clamp(degrees,0,80);return true;
}
bool mw_nis_vehicle_consume(MwNisVehicleConsumer *s,MwOriginalRigidBody *body,
    MwVehicleBodyInitialization *init,const float incoming[16],bool first,
    float seconds,const MwNisVehicleReset *reset){
    if(!s||!body||!init||!finite_values(incoming,16)||!isfinite(seconds)||seconds<0||seconds>1||
       !isfinite(s->constraint_angle_degrees)||s->constraint_angle_degrees<0||s->constraint_angle_degrees>80)return false;
    MwNisVehicleConsumer next=*s;MwOriginalRigidBody b=*body;MwVehicleBodyInitialization bi=*init;
    if(first){
        if(!reset||!reset->reset)return false;
        int result=reset->reset(reset->context,incoming+12,incoming+8,&b,&bi);
        if(result<0||result>1)return false;
        next.has_position=result!=0;
        if(!finite_values(b.position,3)||!finite_values(b.orientation,16))return false;
        memset(b.velocity,0,sizeof(b.velocity));memset(b.angular_velocity,0,sizeof(b.angular_velocity));
    }else{
        if(!s->has_position||!finite_values(s->previous_nis,16)||!finite_values(b.position,3)||!finite_values(b.velocity,3)||!finite_values(b.angular_velocity,3)||!finite_values(b.orientation,16))return false;
        float velocity[3]={0},yaw_velocity=0;
        if(seconds>9.999999974752427e-7f){
            float inv=f32(1/seconds);
            for(unsigned i=0;i<3;i++)velocity[i]=f32(f32(incoming[12+i]-s->previous_nis[12+i])*inv);
            float old=mw_physics_contact_angle_turns(s->previous_nis[10],-s->previous_nis[8]);
            float current=mw_physics_contact_angle_turns(incoming[10],-incoming[8]);
            yaw_velocity=f32(fmaf(current,6.2831854820251465f,-f32(old*6.2831854820251465f))/seconds);
        }
        b.position[0]=incoming[12];b.position[2]=incoming[14];
        b.velocity[0]=velocity[0];b.velocity[2]=velocity[2];b.angular_velocity[1]=yaw_velocity;
        float constrained[16];memcpy(constrained,b.orientation,sizeof(constrained));
        constrained[12]=b.position[0];constrained[13]=b.position[1];constrained[14]=b.position[2];
        float cross[3]={fmaf(constrained[5],incoming[6],-f32(constrained[6]*incoming[5])),
            fmaf(-constrained[4],incoming[6],f32(constrained[6]*incoming[4])),
            fmaf(-constrained[5],incoming[4],f32(constrained[4]*incoming[5]))};
        float x,z;if(!mw_ai_source_asin(clamp(cross[0],-1,1),&z)||!mw_ai_source_asin(clamp(cross[2],-1,1),&x))return false;
        z=f32(z*.15915493667125702f);x=f32(x*.15915493667125702f);
        float limit=f32(f32(s->constraint_angle_degrees*.5f)*.0027777778450399637f);
        float cz=clamp(z,-limit,limit),cx=clamp(x,-limit,limit);
        if(cx!=x&&!rotate(constrained,f32(x-cx),true))return false;
        if(cz!=z&&!rotate(constrained,f32(z-cz),false))return false;
        float inverse[16],relative[16],yaw[16]={0},out[16];memcpy(inverse,constrained,sizeof(inverse));inverse_rigid(inverse);
        multiply(inverse,incoming,relative);
        float turns=mw_physics_contact_angle_turns(relative[8],relative[10]),sn,cs;
        if(!mw_player_source_sincos(f32(turns*6.2831854820251465f),&sn,&cs))return false;
        yaw[0]=yaw[10]=cs;yaw[2]=-sn;yaw[8]=sn;yaw[5]=yaw[15]=1;
        multiply(yaw,constrained,out);
        memcpy(next.constrained_orientation,out,sizeof(out));
        if(!mw_original_rigid_body_set_orientation(&b,out))return false;
    }
    memcpy(next.previous_nis,incoming,sizeof(next.previous_nis));if(!first)next.has_position=true;
    *s=next;*body=b;*init=bi;return true;
}
bool mw_nis_vehicle_render(const MwOriginalRigidBody *body,const float offset[3],float model[16],float source[16]){
    if(!body||!finite_values(body->orientation,16)||!finite_values(body->position,3)||!finite_values(offset,3)||(!model&&!source))return false;
    float b[16],m[16],s[16],zero[3]={0};memcpy(b,body->orientation,sizeof(b));memcpy(b+12,body->position,12);
    if(!mw_vehicle_render_matrix(b,offset,m)||!mw_vehicle_render_matrix(b,zero,s))return false;
    if(model)memcpy(model,m,sizeof(m));
    if(source)memcpy(source,s,sizeof(s));
    return true;
}
bool mw_opening_cinema_bind_vehicles(MwOpeningCinema *c,
    const MwOpeningNisVehicleBinding *racers,size_t nr,
    const MwOpeningNisVehicleBinding *police,size_t np,uintptr_t local){
    if(!c||!c->playing||c->failed||nr>8||np>8||!nr||!racers||(!police&&np)||!local)return false;
    MwOpeningNisVehicleBinding next[MW_OPENING_NIS_ACTORS]={0};bool found=false;
    memcpy(next,racers,nr*sizeof(*racers));if(np)memcpy(next+8,police,np*sizeof(*police));
    for(unsigned i=0;i<MW_OPENING_NIS_ACTORS;i++){
        MwOpeningNisVehicleBinding *b=next+i;if(!b->actor)continue;
        if(!b->consumer||!b->body||!b->initialization||!b->reset.reset||!finite_values(b->model_offset,3))return false;
        if(b->actor==local){if(i>=8||found)return false;found=true;}
        for(unsigned j=0;j<i;j++)if(next[j].actor&&(next[j].actor==b->actor||next[j].consumer==b->consumer||next[j].body==b->body||next[j].initialization==b->initialization))return false;
    }
    if(!found)return false;
    memcpy(c->vehicles,next,sizeof(next));memset(c->resolved_vehicles,0,sizeof(c->resolved_vehicles));
    for(unsigned i=0;i<MW_OPENING_NIS_ACTORS;i++)if(next[i].actor){next[i].consumer->has_position=false;}
    c->local_player_actor=local;c->vehicles_bound=true;return true;
}
bool mw_opening_cinema_apply_vehicles(MwOpeningCinema *c,float dt,MwOpeningNisVehicleGround ground,void *context){
    if(!c||!c->playing||c->failed||!c->vehicles_bound||!c->vehicle_scratch||!ground||!isfinite(dt)||dt<0||dt>1)return false;
    MwNisVehicleConsumer *consumers=c->vehicle_scratch->consumers;
    MwOriginalRigidBody *bodies=c->vehicle_scratch->bodies;
    MwVehicleBodyInitialization *init=c->vehicle_scratch->initialization;
    MwOpeningNisVehiclePose *out=c->vehicle_scratch->poses;
    memset(out,0,sizeof(c->vehicle_scratch->poses));
    c->vehicle_failure_slot=UINT32_MAX;c->vehicle_failure_stage=0;
    for(unsigned i=0;i<MW_OPENING_NIS_ACTORS;i++){
        MwOpeningNisVehicleBinding *binding=c->vehicles+i;
        if(!c->actors[i].present||!binding->actor)continue;
        consumers[i]=*binding->consumer;bodies[i]=*binding->body;init[i]=*binding->initialization;
        float bond[16];memcpy(bond,c->actors[i].bond,sizeof(bond));bool hit=false;float height=0;
        c->vehicle_failure_slot=i;memcpy(c->vehicle_failure_point,bond+12,12);
        c->vehicle_failure_stage=1;if(!ground(context,bond+12,&hit,&height))return false;
        c->vehicle_failure_stage=2;if(!mw_nis_pose_ground_height(bond,hit,height))return false;
        c->vehicle_failure_stage=3;if(!mw_nis_vehicle_consume(consumers+i,bodies+i,init+i,bond,!consumers[i].has_position,dt,&binding->reset))return false;
        c->vehicle_failure_stage=4;if(!mw_nis_vehicle_render(bodies+i,binding->model_offset,out[i].model_source,out[i].body_source))return false;
        out[i].ground_hit=hit;out[i].ground_height=height;
        out[i].present=true;out[i].actor=binding->actor;
    }
    for(unsigned i=0;i<MW_OPENING_NIS_ACTORS;i++)if(out[i].present){
        *c->vehicles[i].consumer=consumers[i];*c->vehicles[i].body=bodies[i];*c->vehicles[i].initialization=init[i];
    }
    memcpy(c->resolved_vehicles,out,sizeof(c->resolved_vehicles));c->vehicle_failure_slot=UINT32_MAX;c->vehicle_failure_stage=0;return true;
}
bool mw_opening_cinema_bound_camera(MwOpeningCinema *c,MwOpeningNisLocalPlayer player,void *context,MwNisCamera *out){
    float source[16];return c&&c->vehicles_bound&&c->local_player_actor&&player&&
        player(context,c->local_player_actor,source)&&mw_opening_cinema_camera(c,source,out);
}
