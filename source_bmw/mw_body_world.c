#include "mw_body_world.h"
#include "mw_body_collision.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
#include <stddef.h>
_Static_assert(sizeof(MwBodyWorldEvent)==128,"source numerical collision info layout");
_Static_assert(offsetof(MwBodyWorldEvent,sliding_velocity)==112,"source sliding velocity offset");
static float f32(float v){volatile float r=v;return r;}
static bool finite_vector(const float*v,unsigned n){for(unsigned i=0;i<n;i++)if(!isfinite(v[i]))return false;return true;}
static float dot(const float a[3],const float b[3]){return fmaf(a[2],b[2],f32(f32(a[0]*b[0])+f32(a[1]*b[1])));}
uint32_t mw_body_world_collision_mask(uint32_t driver){
    return driver==0||driver==3||driver==6?0:driver==2?0x80u:0x40u;
}
bool mw_body_world_begin(MwOriginalRigidBody*b){
    if(!b||b->status>2||b->flags>65535u)return false;
    b->flags|=0x400;return true;
}
bool mw_body_world_after_integration(MwOriginalRigidBody*b,float mass,const MwVehicleBodySpec*s,uint16_t*previous){
    if(!b||!s||!previous||b->status>2||b->flags>65535u||!isfinite(mass)||mass<=0||!isfinite(s->gravity))return false;
    float gravity=0;if(b->status==0&&!(b->flags&2)){gravity=fmaf(s->gravity,mass,0);if(!isfinite(gravity))return false;}
    memset(b->force,0,sizeof b->force);memset(b->torque,0,sizeof b->torque);
    if(b->status==0){*previous=(uint16_t)b->flags;b->force[1]=gravity;}
    return true;
}
int mw_body_world_wall(MwOriginalRigidBody*b,float mass,const MwVehicleBodySpec*s,
    bool player,const float forward[3],const MwVehicleWorldContact*c,float surface,
    uint32_t entity,uint32_t primitive_surface,MwBodyWorldEvent*out){
    if(!b||!s||!c||!forward||!out||!isfinite(mass)||mass<=0||!isfinite(surface)||surface<0||
       !finite_vector(c->point,3)||!finite_vector(c->normal,3)||!isfinite(c->penetration)||
       !finite_vector(b->position,3)||!finite_vector(b->velocity,3)||!finite_vector(b->angular_velocity,3)||
       !finite_vector(b->orientation,16)||!finite_vector(b->inertia,3)||!finite_vector(b->local_cg,3)||
       !finite_vector(forward,3)||!finite_vector(s->wall_elasticity,3)||!finite_vector(s->world_moment_scale,3))return -1;
    MwOriginalRigidBody body=*b;MwBodyCollisionState state={0};MwBodyCollisionInput contact={.passes=16};
    body.flags|=4;
    if(c->penetration>0)for(unsigned k=0;k<3;k++)body.position[k]=f32(body.position[k]+f32(c->normal[k]*c->penetration));
    state.mass=mass;memcpy(state.inertia,body.inertia,12);memcpy(state.local_cg,body.local_cg,12);
    memcpy(state.position,body.position,12);memcpy(state.orientation,body.orientation,64);
    memcpy(state.velocity,body.velocity,12);memcpy(state.angular_velocity,body.angular_velocity,12);
    /* Source Moment constructor initializes inertialScale=(1,1,1), then
       RBVehicle::ModifyCollision installs WORLD_MOMENT_SCALE. */
    for(unsigned k=0;k<3;k++)state.moment_scale[k]=1;
    float local[3];for(unsigned k=0;k<3;k++)local[k]=f32(dot(c->normal,body.orientation+4*k)*s->wall_elasticity[k]);
    state.extra_normal_accumulation=mw_gekko_sqrt_newton1(dot(local,local));
    if(!mw_vehicle_world_modify_collision(&state,player,forward,body.velocity,c->normal,s->world_moment_scale))return -1;
    if(mw_body_collision_world_friction(s->wall_friction,2,surface,contact.friction)<0)return -1;
    memcpy(contact.point,c->point,12);memcpy(contact.normal,c->normal,12);
    MwBodyCollisionResponse response;int result=mw_body_collision_response(&state,&contact,&response);if(result<0)return -1;
    MwBodyWorldEvent event={0};
    if(result){
        event.force=mw_gekko_sqrt_newton1(dot(response.normal_impulse,response.normal_impulse));
        if(!isfinite(event.force))return -1;
        memcpy(event.position,c->point,12);memcpy(event.normal,c->normal,12);
        event.object_a_surface=primitive_surface;event.object_b_surface=c->material_key;
        event.object_a=entity;event.type_flags=0x40000000u|(response.friction_branch==2?0x01000000u:0);
        memcpy(event.object_a_velocity,body.velocity,12);
        memcpy(event.closing_velocity,response.initial_normal_velocity,12);
        memcpy(event.sliding_velocity,response.initial_tangent_velocity,12);
        event.impulse_a=f32(event.force*f32(1.0f/mass));
        float arm[3];for(unsigned k=0;k<3;k++)arm[k]=f32(c->point[k]-body.position[k]);
        /* GetLocalVector transposes then VU0 transforms: its Y multiply is
           fused with the rounded X product, unlike the source Dot leaf. */
        for(unsigned k=0;k<3;k++){
            const float *axis=body.orientation+4*k;
            event.arm_a[k]=fmaf(arm[2],axis[2],fmaf(arm[1],axis[1],f32(arm[0]*axis[0])));
        }
        memcpy(body.velocity,response.velocity,12);memcpy(body.angular_velocity,response.angular_velocity,12);
    }
    *b=body;*out=event;return result&&event.force>0?1:0;
}

_Static_assert(sizeof(MwBodyGroundPacket)==48,"source ground CollisionPacket layout");
_Static_assert(offsetof(MwBodyGroundPacket,arm)==32,"source ground local arm offset");
int mw_body_world_ground(MwOriginalRigidBody *b,float mass,const MwVehicleBodySpec *s,
    const MwBodyGroundContact *contacts,size_t count,uint32_t entity,MwBodyGroundResult *out){
    if(!b||!s||!out||(!contacts&&count)||count>32||!isfinite(mass)||mass<=0||
       !finite_vector(b->position,3)||!finite_vector(b->velocity,3)||
       !finite_vector(b->angular_velocity,3)||!finite_vector(b->orientation,16)||
       !finite_vector(b->inertia,3)||!finite_vector(b->local_cg,3)||
       !finite_vector(s->ground_elasticity,3)||!finite_vector(s->ground_moment_scale,3))return -1;
    MwBodyGroundResult result={.selected_packet=SIZE_MAX};
    /* Validate the whole bounded input before publishing a partial response. */
    for(size_t i=0;i<count;i++){
        const MwBodyGroundContact *c=contacts+i;const MwBodyGroundPacket *p=&c->packet;
        if(!finite_vector(p->lever,3)||!finite_vector(p->normal,3)||
           !finite_vector(p->arm,3)||!isfinite(p->penetration)||
           !isfinite(c->surface_ground_friction)||c->surface_ground_friction<0)return -1;
    }
    for(size_t i=0;i<count;i++){
        const MwBodyGroundContact *c=contacts+i;const MwBodyGroundPacket *p=&c->packet;
        MwBodyCollisionState state={0};MwBodyCollisionInput input={.passes=16};
        state.mass=mass;memcpy(state.inertia,b->inertia,12);memcpy(state.local_cg,b->local_cg,12);
        memcpy(state.position,b->position,12);memcpy(state.orientation,b->orientation,64);
        memcpy(state.velocity,b->velocity,12);memcpy(state.angular_velocity,b->angular_velocity,12);
        memcpy(state.moment_scale,s->ground_moment_scale,12);
        for(unsigned k=0;k<3;k++)input.point[k]=f32(p->lever[k]+b->position[k]);
        memcpy(input.normal,p->normal,12);
        if(mw_body_collision_world_friction(s->ground_friction,2,c->surface_ground_friction,input.friction)<0)return -1;
        float local[3];for(unsigned k=0;k<3;k++)local[k]=f32(dot(p->normal,b->orientation+4*k)*s->ground_elasticity[k]);
        state.extra_normal_accumulation=mw_gekko_sqrt_newton1(dot(local,local));
        MwBodyCollisionResponse response;int hit=mw_body_collision_response(&state,&input,&response);if(hit<0)return -1;
        if(!hit)continue;
        MwBodyWorldEvent *e=&result.event;
        memcpy(e->position,input.point,12);memcpy(e->normal,p->normal,12);
        e->object_a_surface=p->body_surface;e->object_b_surface=p->surface;e->object_a=entity;
        e->type_flags=0x60000000u|(response.friction_branch==2?0x01000000u:0);
        e->force=mw_gekko_sqrt_newton1(dot(response.normal_impulse,response.normal_impulse));
        if(!isfinite(e->force))return -1;
        memcpy(e->object_a_velocity,b->velocity,12);memcpy(e->arm_a,p->arm,12);
        memcpy(e->closing_velocity,response.initial_normal_velocity,12);
        memcpy(e->sliding_velocity,response.initial_tangent_velocity,12);
        e->impulse_a=f32(e->force*f32(1.0f/mass));
        result.selected_packet=i;
        memcpy(b->velocity,response.velocity,12);memcpy(b->angular_velocity,response.angular_velocity,12);
        *out=result;return 1;
    }
    *out=result;return 0;
}
