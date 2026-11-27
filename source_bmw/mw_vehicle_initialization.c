#include "mw_vehicle_initialization.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static bool finite_n(const float *p,unsigned n)
{if(!p)return false;for(unsigned i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
/* Gekko paired-single length: ps_sum0(x*x,y*y), then ps_madd(z,z,sum). */
static float length_squared(const float p[3])
{float xy=p[0]*p[0]+p[1]*p[1];return fmaf(p[2],p[2],xy);}
static void unit(float p[3])
{float root=mw_gekko_sqrt_newton1(length_squared(p));float scale=root==0?0:1/root;
 for(unsigned i=0;i<3;i++)p[i]*=scale;}
static void cross(const float a[3],const float b[3],float out[3])
{/* Original paired-single helper negates the final y/z lanes. Reversing
    either subtraction changes binary32 rounding and signed zero. */
 float p[3];p[0]=fmaf(a[1],b[2],-(b[1]*a[2]));
 p[1]=-fmaf(a[0],b[2],-(b[0]*a[2]));
 p[2]=-fmaf(a[1],b[0],-(b[1]*a[0]));memcpy(out,p,sizeof(p));}
static void transform(const float p[3],const float m[16],float out[3])
{float r[3];for(unsigned i=0;i<3;i++){float x=p[0]*m[i];x=fmaf(p[1],m[4+i],x);r[i]=fmaf(p[2],m[8+i],x);}memcpy(out,r,sizeof(r));}
static void midpoint(const float a[3],const float b[3],float out[3])
{for(unsigned i=0;i<3;i++)out[i]=(a[i]+b[i])*.5f;}
bool mw_vehicle_model_offset(const int16_t extra[3],float out[3])
{
 if(!extra||!out)return false;
 const float scale=.0010000000474974513f;
 float offset[3]={(float)extra[2]*scale,-((float)extra[0]*scale),(float)extra[1]*scale};
 memcpy(out,offset,sizeof(offset));return true;
}
bool mw_vehicle_render_matrix(const float b[16],const float offset[3],float out[16])
{
 if(!out||!finite_n(b,16)||!finite_n(offset,3))return false;
 float m[16]={b[10],-b[8],b[9],b[11],-b[2],b[0],-b[1],b[3],
              b[6],-b[4],b[5],b[7],b[14],-b[12],b[13],b[15]};
 for(unsigned i=0;i<3;i++){
  /* Original ps_muls0, ps_madds1, ps_madds0, ps_madds1. The
     fourth offset lane is the constructor's zero, not point-w=1. */
  float v=m[i]*offset[0];v=fmaf(m[4+i],offset[1],v);
  v=fmaf(m[8+i],offset[2],v);v=fmaf(m[12+i],0,v);
  m[12+i]-=v;
 }
 if(!finite_n(m,16))return false;
 memcpy(out,m,sizeof(m));return true;
}
bool mw_vehicle_spawn_matrix(const float forward[3],const float *given_up,float matrix[16])
{
 if(!matrix||!finite_n(forward,3)||(given_up&&!finite_n(given_up,3)))return false;
 float f[3],r[3],u[3]={0,1,0};memcpy(f,forward,sizeof(f));
 if(given_up)memcpy(u,given_up,sizeof(u));
 unit(f);cross(u,f,r);unit(r);cross(f,r,u);
 float m[16]={0};m[15]=1;memcpy(m,r,12);memcpy(m+4,u,12);memcpy(m+8,f,12);
 if(!finite_n(m,16))return false;
 memcpy(matrix,m,sizeof(m));return true;
}
bool mw_vehicle_body_construct(const MwVehicleBodyConstruction *p,
 MwOriginalRigidBody *out,MwVehicleBodyInitialization *initialization)
{
 if(!p||!out||!initialization||!finite_n(p->position,3)||!finite_n(p->velocity,3)||
 !finite_n(p->angular_velocity,3)||!finite_n(p->matrix,16)||!finite_n(p->local_cg,3)||
 !finite_n(p->drag,3)||!finite_n(p->angular_drag,3)||!finite_n(p->physical.inertia,3)||
 !finite_n(p->physical.halfextent,3)||!isfinite(p->physical.mass)||p->physical.mass<=0)return false;
 MwOriginalRigidBody s={0};MwVehicleBodyInitialization init={0};
 s.inverse_mass=1/p->physical.mass;memcpy(s.position,p->position,12);
 memcpy(s.inertia,p->physical.inertia,12);memcpy(s.local_cg,p->local_cg,12);
 if(p->active){memcpy(s.velocity,p->velocity,12);memcpy(s.angular_velocity,p->angular_velocity,12);}
 else s.status=1;
 if(length_squared(p->drag)>0)s.flags|=0x20;
 if(length_squared(p->angular_drag)>0)s.flags|=0x800;
 if(p->simable_type==1)s.flags|=0x40;
 s.flags|=0x200; /* Final original geometry-registration status bit. */
 if(!mw_original_rigid_body_set_orientation(&s,p->matrix))return false;
 for(unsigned i=0;i<3;i++)init.dimension[i]=fmaxf(.0010000000474974513f,p->physical.halfextent[i]);
 init.radius=mw_gekko_sqrt_newton1(length_squared(p->physical.halfextent));
 init.ground_normal[1]=1;
 if(!finite_n(init.dimension,3)||!isfinite(init.radius))return false;
 *out=s;*initialization=init;return true;
}
bool mw_vehicle_body_place(MwOriginalRigidBody *out,MwVehicleBodyInitialization *initialization,
 uint32_t type,const float matrix[16],const float position[3])
{
 if(!out||!initialization||!finite_n(position,3))return false;
 MwOriginalRigidBody s=*out;
 if(!mw_original_rigid_body_set_orientation(&s,matrix))return false;
 s.status=0;s.flags&=~2u;
 memset(s.force,0,sizeof(s.force));memset(s.torque,0,sizeof(s.torque));
 memset(s.velocity,0,sizeof(s.velocity));memset(s.angular_velocity,0,sizeof(s.angular_velocity));
 memcpy(s.position,position,12);
 if(type==1)s.flags|=0x40;else s.flags&=~0x40u;
 *out=s;initialization->status_previous=(uint16_t)s.flags;initialization->levers_in_contact=0;return true;
}
bool mw_vehicle_ground_placement(const MwVehicleGroundPlacementInput *p,
 const MwVehicleGroundPlacementHooks *hooks,MwVehicleGroundPlacement *out)
{
 if(!p||!hooks||!hooks->height||!out||!finite_n(p->position,3)||!finite_n(p->forward,3)||
 !isfinite(p->halfextent_y)||p->halfextent_y<=0||!isfinite(p->mass)||p->mass<=0||
 !isfinite(p->gravity)||!isfinite(p->tuning_ride_height_inches))return false;
 if(p->has_suspension&&(!finite_n(&p->wheel_local[0][0],12)||
 !finite_n(p->spring_stiffness_lb_inches,2)||!finite_n(p->ride_height_inches,2)||
 p->spring_stiffness_lb_inches[0]<=0||p->spring_stiffness_lb_inches[1]<=0))return false;
 MwVehicleGroundPlacement s={0};memcpy(s.position,p->position,12);
 if(!mw_vehicle_spawn_matrix(p->forward,NULL,s.matrix))return false;
 float center[3];memcpy(center,p->position,12);center[1]+=p->halfextent_y;
 float height=0;
 if(!hooks->height(hooks->context,center,true,false,&s.center_hit,&height))return false;
 s.query_count=1;
 if(!s.center_hit){*out=s;return true;}if(!isfinite(height))return false;
 if(!p->has_suspension){s.position[1]=height+p->halfextent_y;s.grounded=true;*out=s;return true;}
 center[1]=height;
 float point[4][3],local_average[3]={0},weight=p->gravity*p->mass;s.grounded=true;
 for(unsigned w=0;w<4;w++){
   float local[3]={p->wheel_local[w][0],0,p->wheel_local[w][2]};
   for(unsigned i=0;i<3;i++)local_average[i]=local[i]*.25f+local_average[i];
   transform(local,s.matrix,point[w]);for(unsigned i=0;i<3;i++)point[w][i]+=center[i];
   memcpy(s.wheel_query[w],point[w],12);
   if(!hooks->height(hooks->context,point[w],false,true,&s.wheel_hit[w],&height))return false;
   s.query_count++;
   if(s.wheel_hit[w]){
     if(!isfinite(height))return false;
     float compression=0;
     if(weight<0){float force=weight*.25f;float stiffness=p->spring_stiffness_lb_inches[w>>1]*175.126800537109375f;compression=-force/stiffness;}
     s.compression[w]=compression;
     float ride=p->ride_height_inches[w>>1]*.02539999969303608f;
     if(p->tunings_present)ride=fmaf(p->tuning_ride_height_inches,.02539999969303608f,ride);
     point[w][1]=(p->halfextent_y+height)+(ride-compression);
   }else s.grounded=false;
 }
 if(s.grounded){
   float front[3],rear[3],left[3],right[3],f[3],r[3],u[3];
   midpoint(point[0],point[1],front);midpoint(point[2],point[3],rear);
   midpoint(point[0],point[2],left);midpoint(point[1],point[3],right);
   for(unsigned i=0;i<3;i++){f[i]=front[i]-rear[i];r[i]=right[i]-left[i];}
   unit(f);unit(r);cross(f,r,u);unit(u);cross(u,f,r);unit(r);
   memcpy(s.matrix,r,12);memcpy(s.matrix+4,u,12);memcpy(s.matrix+8,f,12);
   float average[3],a[3],b[3];transform(local_average,s.matrix,average);
   midpoint(front,rear,a);midpoint(right,left,b);midpoint(a,b,s.position);
   for(unsigned i=0;i<3;i++)s.position[i]-=average[i];
 }
 if(!finite_n(s.position,3)||!finite_n(s.matrix,16))return false;
 *out=s;return true;
}
