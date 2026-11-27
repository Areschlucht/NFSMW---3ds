#include "mw_body_object_collision.h"
#include <math.h>
#include <string.h>
static bool finite_n(const float *v,unsigned n){for(unsigned i=0;i<n;i++)if(!isfinite(v[i]))return false;return true;}
bool mw_body_object_moment_construct(const MwOriginalRigidBody *body,float mass,bool immobile,float braking,MwBodyObjectMoment *out){
 if(!body||!out||!isfinite(mass)||mass<=0||!isfinite(braking)||
  !finite_n(body->orientation,16)||!finite_n(body->inertia,3)||!finite_n(body->local_cg,3)||
  !finite_n(body->velocity,3)||!finite_n(body->angular_velocity,3)||!finite_n(body->position,3))return false;
 MwBodyObjectMoment m={0};memcpy(m.orientation,body->orientation,64);
 for(unsigned r=0;r<4;r++)for(unsigned c=0;c<4;c++)m.orientation_inverse[4*r+c]=m.orientation[4*c+r];
 memcpy(m.inertia,body->inertia,12);memcpy(m.cg,body->local_cg,12);
 memcpy(m.velocity,body->velocity,12);memcpy(m.angular_velocity,body->angular_velocity,12);memcpy(m.position,body->position,12);
 m.moment_scale[0]=m.moment_scale[1]=m.moment_scale[2]=1;m.mass=mass;m.inverse_mass=1.0f/mass;
 m.immobile=immobile;m.braking_force=braking;*out=m;return true;
}

static float dot3(const float a[3],const float b[3]){
 return fmaf(a[2],b[2],(a[0]*b[0])+(a[1]*b[1]));
}
int mw_body_object_separate(MwOriginalRigidBody *a,float mass_a,
 uint32_t type_a,bool immobile_a,MwOriginalRigidBody *b,float mass_b,
 uint32_t type_b,bool immobile_b,const float normal[3],float point[3],
 float depth,bool penetrates_other){
 if(!a||!b||a==b||!normal||!point||!finite_n(normal,3)||!finite_n(point,3)||
 !finite_n(a->position,3)||!finite_n(b->position,3)||
 !finite_n(a->velocity,3)||!finite_n(b->velocity,3)||
 !isfinite(mass_a)||!isfinite(mass_b)||mass_a<=0||mass_b<=0||!isfinite(depth))return -1;
 /* Exact original constant803FAB98, not a replacement contact tolerance. */
 const float epsilon=0x1.0c6f7ap-20f;
 if(depth<=epsilon)return 0;
 float share_a,share_b;
 if(immobile_a!=immobile_b){share_a=immobile_b?1.0f:0.0f;share_b=immobile_b?0.0f:1.0f;}
 else if(immobile_a)return 0;
 else {
  float va=-dot3(a->velocity,normal),vb=dot3(b->velocity,normal),sum=va+vb;
  if(fabsf(sum)>epsilon&&type_a==type_b&&type_a==2){
   float factor=depth/sum,b_distance=vb*factor,a_distance=va*factor;
   if(sum>0){share_a=a_distance/depth;share_b=b_distance/depth;}
   else {share_a=b_distance/depth;share_b=a_distance/depth;}
   if(share_a>1){share_a=1;share_b=0;}
   else if(share_b>1){share_b=1;share_a=0;}
  }else {share_b=mass_a/(mass_a+mass_b);share_a=1.0f-share_b;}
 }
 float scale_a=share_a*depth,scale_b=share_b*(-depth);
 float pa[3],pb[3],pp[3];
 for(unsigned k=0;k<3;k++){
  float da=normal[k]*scale_a,db=normal[k]*scale_b;
  pa[k]=a->position[k]+da;pb[k]=b->position[k]+db;
  pp[k]=point[k]+(penetrates_other?da:db);
 }
 if(!finite_n(pa,3)||!finite_n(pb,3)||!finite_n(pp,3))return -1;
 memcpy(a->position,pa,12);memcpy(b->position,pb,12);memcpy(point,pp,12);return 1;
}

bool mw_body_object_is_immobile(const MwOriginalRigidBody *body,const MwVehicleBodySpec *spec){
 return body&&spec&&(spec->immobile_object_collisions||(body->flags&2u)!=0);
}
bool mw_body_object_modify_base(MwBodyObjectMoment *moment,const MwOriginalRigidBody *body,
 const MwVehicleBodySpec *spec,float detach_force,bool other_immobile){
 if(!moment||!body||!spec||!finite_n(spec->object_moment_scale,4)||
 !isfinite(detach_force)||!isfinite(moment->mass)||moment->mass<=0)return false;
 MwBodyObjectMoment m=*moment;
 if(!other_immobile){
  if(spec->immobile_object_collisions){m.immobile=1;m.braking_force=0;}
  else if(body->flags&2u){m.immobile=1;m.braking_force=detach_force;}
 }
 memcpy(m.moment_scale,spec->object_moment_scale,12);
 if(spec->object_moment_scale[3]>0){
  m.mass=m.mass*spec->object_moment_scale[3];m.inverse_mass=1.0f/m.mass;
  if(!isfinite(m.mass)||!isfinite(m.inverse_mass))return false;
 }
 if(body->flags&0x80u)m.fixed_cg=1;
 *moment=m;return true;
}
