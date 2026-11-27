#include "mw_body_object_collision.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static bool finite_n(const float *v,unsigned n){for(unsigned i=0;i<n;i++)if(!isfinite(v[i]))return false;return true;}
static float dot3(const float a[3],const float b[3]){return fmaf(a[2],b[2],(a[0]*b[0])+(a[1]*b[1]));}

int mw_body_object_resolve_modified(MwOriginalRigidBody *a,float mass_a,
 uint32_t type_a,const MwBodyObjectMoment *modified_a,uint32_t entity_a,
 uint32_t surface_a,MwOriginalRigidBody *b,float mass_b,uint32_t type_b,
 const MwBodyObjectMoment *modified_b,uint32_t entity_b,uint32_t surface_b,
 const MwBodyObjectPlane *contact,float depth,bool penetrates,MwBodyObjectResolved *out){
 if(!a||!b||a==b||!modified_a||!modified_b||!contact||!out||a->status>2||b->status>2||
 a->flags>65535u||b->flags>65535u)return -1;
 MwOriginalRigidBody ba=*a,bb=*b;MwBodyObjectMoment ma=*modified_a,mb=*modified_b;
 MwBodyObjectPlane plane=*contact;MwBodyObjectResolved resolved={0};
 if(ma.immobile&&mb.immobile){
  if(ma.braking_force>0){ma.immobile=0;ma.braking_force=0;}
  if(mb.braking_force>0){mb.immobile=0;mb.braking_force=0;}
 }
 int separated=mw_body_object_separate(&ba,mass_a,type_a,ma.immobile!=0,
  &bb,mass_b,type_b,mb.immobile!=0,plane.normal,plane.point,depth,penetrates);
 if(separated<0)return -1;
 ba.flags|=8;bb.flags|=8;
 resolved.separated=separated!=0;
 if(!separated){*a=ba;*b=bb;*out=resolved;return 0;}
 memcpy(ma.position,ba.position,12);memcpy(mb.position,bb.position,12);
 int reacted=mw_body_object_react(&ma,&mb,&plane,32);if(reacted<0)return -1;
 if(!reacted){*a=ba;*b=bb;*out=resolved;return 0;}
 resolved.reacted=true;MwBodyWorldEvent *e=&resolved.event;
 e->force=mw_gekko_sqrt_newton1(dot3(ma.normal_impulse,ma.normal_impulse));
 memcpy(e->normal,contact->normal,12);memcpy(e->position,contact->point,12);
 memcpy(e->closing_velocity,ma.closing_velocity,12);memcpy(e->sliding_velocity,ma.sliding_velocity,12);
 memcpy(e->object_a_velocity,ba.velocity,12);memcpy(e->object_b_velocity,bb.velocity,12);
 e->type_flags=0x20000000u|((ma.friction_state==2||mb.friction_state==2)?0x01000000u:0);
 if(!ma.immobile){memcpy(ba.velocity,ma.velocity,12);memcpy(ba.angular_velocity,ma.angular_velocity,12);ba.status=0;ba.flags|=0x40;}
 else e->type_flags|=0x10000000u;
 if(!mb.immobile){memcpy(bb.velocity,mb.velocity,12);memcpy(bb.angular_velocity,mb.angular_velocity,12);bb.status=0;bb.flags|=0x40;}
 else e->type_flags|=0x04000000u;
 float denominator=ma.immobile?mb.mass:ma.mass;
 e->impulse_a=e->force*(denominator>0?1.0f/denominator:0.0f);
 denominator=mb.immobile?ma.mass:mb.mass;
 e->impulse_b=e->force*(denominator>0?1.0f/denominator:0.0f);
 e->object_a=entity_a;e->object_b=entity_b;e->object_a_surface=surface_a;e->object_b_surface=surface_b;
 float arm_a[3],arm_b[3];
 for(unsigned k=0;k<3;k++){arm_a[k]=contact->point[k]-ba.position[k];arm_b[k]=contact->point[k]-bb.position[k];}
 for(unsigned k=0;k<3;k++){
  const float *ax=ba.orientation+4*k,*bx=bb.orientation+4*k;
  e->arm_a[k]=fmaf(ax[2],arm_a[2],fmaf(ax[1],arm_a[1],ax[0]*arm_a[0]));
  e->arm_b[k]=fmaf(bx[2],arm_b[2],fmaf(bx[1],arm_b[1],bx[0]*arm_b[0]));
 }
 resolved.detached_a=!ma.immobile&&(ba.flags&2u)!=0;
 resolved.detached_b=!mb.immobile&&(bb.flags&2u)!=0;
 if(resolved.detached_a){e->type_flags|=0x08000000u;ba.flags&=~2u;}
 if(resolved.detached_b){e->type_flags|=0x02000000u;bb.flags&=~2u;}
 if(!isfinite(e->force)||!isfinite(e->impulse_a)||!isfinite(e->impulse_b)||
 !finite_n(e->arm_a,3)||!finite_n(e->arm_b,3))return -1;
 *a=ba;*b=bb;*out=resolved;return 1;
}

int mw_body_object_resolve(MwBodyObjectOwner *a,MwBodyObjectOwner *b,
 const float normal[3],const float point[3],float depth,bool penetrates,
 uint32_t surface_a,uint32_t surface_b,float frame_time,MwBodyObjectResolved *out){
 if(!a||!b||a==b||!a->body||!b->body||a->body==b->body||!a->spec||!b->spec||
 !normal||!point||!out||!isfinite(frame_time)||!finite_n(normal,3)||!finite_n(point,3)||
 a->body_class>MW_BODY_OBJECT_VEHICLE||b->body_class>MW_BODY_OBJECT_VEHICLE||
 (a->body_class==MW_BODY_OBJECT_VEHICLE&&!a->vehicle_policy)||
 (b->body_class==MW_BODY_OBJECT_VEHICLE&&!b->vehicle_policy))return -1;
 bool blocked_a=a->body_class==MW_BODY_OBJECT_VEHICLE&&a->invulnerable_state!=0;
 bool blocked_b=b->body_class==MW_BODY_OBJECT_VEHICLE&&b->invulnerable_state!=0;
 if(blocked_a||blocked_b){
  if(blocked_a)a->last_penetration=frame_time;
  if(blocked_b)b->last_penetration=frame_time;
  memset(out,0,sizeof(*out));return 0;
 }
 MwBodyObjectMoment ma,mb;
 bool immobile_a=mw_body_object_is_immobile(a->body,a->spec);
 bool immobile_b=mw_body_object_is_immobile(b->body,b->spec);
 if(!mw_body_object_moment_construct(a->body,a->mass,immobile_a,0,&ma)||
 !mw_body_object_moment_construct(b->body,b->mass,immobile_b,0,&mb))return -1;
 MwBodyObjectPlane plane;memcpy(plane.point,point,12);memcpy(plane.normal,normal,12);
 if(!finite_n(a->spec->object_friction,2)||!finite_n(b->spec->object_friction,2)||
 !finite_n(a->spec->object_elasticity,3)||!finite_n(b->spec->object_elasticity,3))return -1;
 for(unsigned k=0;k<2;k++)if(a->spec->object_friction[k]<0||b->spec->object_friction[k]<0)return -1;
 float sticking=mw_gekko_sqrt_newton1(a->spec->object_friction[0]*b->spec->object_friction[0]);
 float sliding=mw_gekko_sqrt_newton1(a->spec->object_friction[1]*b->spec->object_friction[1]);
 plane.friction[0]=sticking>=sliding?sliding:sticking;plane.friction[1]=sticking;
 float local_a[3],local_b[3];
 for(unsigned k=0;k<3;k++){
  local_a[k]=dot3(normal,a->body->orientation+4*k)*a->spec->object_elasticity[k];
  local_b[k]=dot3(normal,b->body->orientation+4*k)*b->spec->object_elasticity[k];
 }
 ma.elasticity=mw_gekko_sqrt_newton1(dot3(local_a,local_a));
 mb.elasticity=mw_gekko_sqrt_newton1(dot3(local_b,local_b));
 bool ok_a=a->body_class==MW_BODY_OBJECT_VEHICLE?
 mw_body_object_modify_vehicle(&ma,a->body,a->spec,a->detach_force,immobile_b,&plane,a->vehicle_policy):
 mw_body_object_modify_base(&ma,a->body,a->spec,a->detach_force,immobile_b);
 bool ok_b=b->body_class==MW_BODY_OBJECT_VEHICLE?
 mw_body_object_modify_vehicle(&mb,b->body,b->spec,b->detach_force,immobile_a,&plane,b->vehicle_policy):
 mw_body_object_modify_base(&mb,b->body,b->spec,b->detach_force,immobile_a);
 if(!ok_a||!ok_b)return -1;
 return mw_body_object_resolve_modified(a->body,a->mass,a->simable_type,&ma,a->entity_id,
 surface_a,b->body,b->mass,b->simable_type,&mb,b->entity_id,surface_b,&plane,depth,penetrates,out);
}
