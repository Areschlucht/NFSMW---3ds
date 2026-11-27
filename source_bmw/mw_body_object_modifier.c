#include "mw_body_object_collision.h"
#include <math.h>
#include <string.h>
static bool finite_n(const float *v,unsigned n){for(unsigned k=0;k<n;k++)if(!isfinite(v[k]))return false;return true;}
static float dot3(const float a[3],const float b[3]){return fmaf(a[2],b[2],(a[0]*b[0])+(a[1]*b[1]));}
static bool set_mass(MwBodyObjectMoment *m,float mass){
 if(!isfinite(mass)||mass<=0)return false;
 m->mass=mass;m->inverse_mass=1.0f/mass;return isfinite(m->inverse_mass);
}
bool mw_body_object_modify_vehicle(MwBodyObjectMoment *moment,const MwOriginalRigidBody *body,
 const MwVehicleBodySpec *spec,float detach_force,bool other_immobile,
 const MwBodyObjectPlane *plane,const MwBodyObjectVehiclePolicy *p){
 if(!moment||!body||!spec||!plane||!p||!finite_n(p->forward,3)||
 !finite_n(p->collision_cg,3)||!isfinite(p->collision_mass)||
 !finite_n(plane->point,3)||!finite_n(plane->normal,3))return false;
 MwBodyObjectMoment m=*moment;
 if(!mw_body_object_modify_base(&m,body,spec,detach_force,other_immobile))return false;
 if(p->is_animating){m.immobile=1;m.braking_force=0;}
 else if(p->other_simable_type==1){
  if(p->is_player){
   if(p->suspension_present&&p->wheels_on_ground>2&&
    p->other_suspension_present&&p->other_wheels_on_ground>2)
    m.cg[1]=(plane->point[1]-body->position[1])+(-0.125f);
  }else if(p->player_reactions_present&&p->other_vehicle_present&&
   (p->other_driver_class==3||p->other_driver_class==0)){
   float offset[3];for(unsigned k=0;k<3;k++)offset[k]=plane->point[k]-body->position[k];
   float along=dot3(offset,p->forward),facing=fabsf(dot3(plane->normal,p->forward));
   unsigned index=along>0?(facing>=0.707f?2u:1u):(facing>=0.707f?3u:0u);
   const MwBodyObjectReaction *reaction=&p->reactions[index];
   if(!finite_n((const float *)reaction,6))return false;
   float elasticity=m.elasticity+reaction->elasticity;
   if(elasticity>1)elasticity=1;
   if(elasticity<0)elasticity=0;
   m.elasticity=elasticity;
   if(reaction->mass_scale>0){
    for(unsigned k=0;k<3;k++)m.inertia[k]=m.inertia[k]*reaction->mass_scale;
    if(!set_mass(&m,m.mass*reaction->mass_scale))return false;
   }
   m.cg[1]=m.cg[1]+reaction->roll_height;m.cg[2]=m.cg[2]+reaction->weight_bias;
  }
 }else if(p->other_simable_type==2&&!other_immobile&&
  p->other_attribute_1f989f01_present&&p->other_attribute_1f989f01){m.immobile=1;m.braking_force=0;}
 if(p->collision_mass>0x1.0c6f7ap-20f&&!m.immobile){
  float inverse=m.mass>0?1.0f/m.mass:0.0f,scale=p->collision_mass*inverse;
  for(unsigned k=0;k<3;k++)m.inertia[k]=m.inertia[k]*scale;
  if(!set_mass(&m,p->collision_mass))return false;
 }
 for(unsigned k=0;k<3;k++)m.cg[k]=m.cg[k]+p->collision_cg[k];
 if(!finite_n(m.inertia,3)||!finite_n(m.cg,3))return false;
 *moment=m;return true;
}
