#include "mw_body_object_collision.h"
#include <math.h>
#include <string.h>
static bool finite_n(const float *v,unsigned n){for(unsigned k=0;k<n;k++)if(!isfinite(v[k]))return false;return true;}
static void position(const MwOriginalRigidBody *b,const float local[3],float out[3]){
 for(unsigned k=0;k<3;k++){
  float x=local[0]*b->orientation[k];x=fmaf(local[1],b->orientation[4+k],x);
  x=fmaf(local[2],b->orientation[8+k],x);out[k]=x+b->position[k];
 }
}
bool mw_body_object_actor_bind(MwBodyObjectActor *out,const MwBodyGroundGeometry *geometry){
 if(!out||!geometry||geometry->primitive_count>MW_BODY_GROUND_GEOMETRY_PRIMITIVES||
 !isfinite(geometry->primitive_radius)||geometry->primitive_radius<0)return false;
 for(unsigned k=0;k<geometry->primitive_count;k++){
  const MwBodyCollisionShape *p=geometry->primitives+k;
  if((p->kind!=1&&p->kind!=2)||!finite_n(p->center,3)||!finite_n(p->half_extents,3)||!finite_n(p->quaternion,4))return false;
 }
 MwBodyObjectActor actor={.geometry=geometry};*out=actor;return true;
}
bool mw_body_object_actor_prepare(MwBodyObjectActor *actor,const MwOriginalRigidBody *body){
 if(!actor||!actor->geometry||!body||actor->geometry->primitive_count>MW_BODY_GROUND_GEOMETRY_PRIMITIVES||
 !finite_n(body->position,3)||!finite_n(body->orientation,16))return false;
 float prepared[MW_BODY_GROUND_GEOMETRY_PRIMITIVES][3];
 for(unsigned k=0;k<actor->geometry->primitive_count;k++){
  position(body,actor->geometry->primitives[k].center,prepared[k]);
  if(!finite_n(prepared[k],3))return false;
 }
 memcpy(actor->previous_position,prepared,actor->geometry->primitive_count*sizeof prepared[0]);
 actor->prepared=true;return true;
}
static bool active(const MwBodyCollisionShape *p){return (p->runtime_flags&2u)!=0&&(p->runtime_flags&8u)==0;}
static bool admitted(const MwBodyObjectOwner *a,const MwBodyObjectOwner *b){
 if(a->body_class==MW_BODY_OBJECT_VEHICLE&&!a->object_collisions_enabled)return false;
 return !((a->body->flags&0x100u)&&(b->body->flags&0x100u));
}
int mw_body_object_overlap(MwBodyObjectOwner *a,const MwBodyObjectActor *actor_a,
 MwBodyObjectOwner *b,const MwBodyObjectActor *actor_b,float time,
 MwBodyObjectResolved *events,size_t capacity,MwBodyObjectOverlapResult *out){
 if(!a||!b||a==b||!a->body||!b->body||a->body==b->body||!actor_a||!actor_b||
 !actor_a->geometry||!actor_b->geometry||!actor_a->prepared||!actor_b->prepared||!out||
 a->body_class>MW_BODY_OBJECT_VEHICLE||b->body_class>MW_BODY_OBJECT_VEHICLE||!isfinite(time))return -1;
 const MwBodyGroundGeometry *ga=actor_a->geometry,*gb=actor_b->geometry;
 if(ga->primitive_count>MW_BODY_GROUND_GEOMETRY_PRIMITIVES||gb->primitive_count>MW_BODY_GROUND_GEOMETRY_PRIMITIVES||
 !finite_n(a->body->position,3)||!finite_n(b->body->position,3)||
 !isfinite(ga->primitive_radius)||!isfinite(gb->primitive_radius))return -1;
 float radius=ga->primitive_radius+gb->primitive_radius,squared=radius*radius;
 if(squared<1)squared=1;
 float delta[3];for(unsigned k=0;k<3;k++)delta[k]=a->body->position[k]-b->body->position[k];
 float distance=fmaf(delta[2],delta[2],(delta[0]*delta[0])+(delta[1]*delta[1]));
 MwBodyObjectOverlapResult result={0};
 if(distance>squared||!admitted(a,b)||!admitted(b,a)){*out=result;return 0;}
 size_t active_a=0,active_b=0;
 for(unsigned k=0;k<ga->primitive_count;k++)active_a+=active(ga->primitives+k);
 for(unsigned k=0;k<gb->primitive_count;k++)active_b+=active(gb->primitives+k);
 if(active_a*active_b>capacity||(!events&&active_a!=0&&active_b!=0))return -2;
 MwOriginalRigidBody body_a=*a->body,body_b=*b->body;
 MwBodyObjectOwner owner_a=*a,owner_b=*b;owner_a.body=&body_a;owner_b.body=&body_b;
 MwVehicleWorldGeometry a_geometry={0};
 for(unsigned i=0;i<ga->primitive_count;i++){
  const MwBodyCollisionShape *pa=ga->primitives+i;if(!active(pa))continue;
  MwVehicleWorldGeometry fresh_a;
  if(!mw_vehicle_world_geometry_shape(pa,actor_a->previous_position[i],&body_a,&fresh_a))return -1;
  /* Geometry.Set preserves previously written contact xyz. This matters for
     the source's coincident-sphere branch, which writes only point.x. */
  memcpy(fresh_a.collision_point,a_geometry.collision_point,12);
  memcpy(fresh_a.collision_normal,a_geometry.collision_normal,12);a_geometry=fresh_a;
  for(unsigned j=0;j<gb->primitive_count;j++){
   const MwBodyCollisionShape *pb=gb->primitives+j;if(!active(pb))continue;
   MwVehicleWorldGeometry b_geometry;
   if(!mw_vehicle_world_geometry_shape(pb,actor_b->previous_position[j],&body_b,&b_geometry))return -1;
   result.tested_pairs++;
   int hit=mw_body_object_intersection(&a_geometry,&b_geometry,&a_geometry);if(hit<0)return -1;
   if(!hit)continue;
   result.contacts++;MwBodyObjectResolved contact;
   int responded=mw_body_object_resolve(&owner_a,&owner_b,a_geometry.collision_normal,
    a_geometry.collision_point,-a_geometry.overlap,a_geometry.penetrates_other!=0,
    pa->material_key,pb->material_key,time,&contact);
   if(responded<0)return responded;
   if(responded)events[result.events++]=contact;
  }
 }
 *a->body=body_a;*b->body=body_b;a->last_penetration=owner_a.last_penetration;b->last_penetration=owner_b.last_penetration;
 *out=result;return 0;
}
