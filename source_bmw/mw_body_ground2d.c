#include "mw_body_ground2d.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static float f32(float v){volatile float x=v;return x;}
static bool finite_values(const float *v,size_t n){for(size_t i=0;i<n;i++)if(!isfinite(v[i]))return false;return true;}
static float length(const float v[3]){return mw_gekko_sqrt_newton1(fmaf(v[2],v[2],f32(f32(v[0]*v[0])+f32(v[1]*v[1]))));}
static void matrix(const float q[4],float m[16]){
 float x=q[0],y=q[1],z=q[2],w=q[3];
 float xx=f32(x*x),yy=f32(y*y),zz=f32(z*z),xy=f32(x*y),xz=f32(x*z),yz=f32(y*z),xw=f32(x*w),yw=f32(y*w),zw=f32(z*w);
 xx=f32(xx+xx);yy=f32(yy+yy);zz=f32(zz+zz);xy=f32(xy+xy);xz=f32(xz+xz);yz=f32(yz+yz);xw=f32(xw+xw);yw=f32(yw+yw);zw=f32(zw+zw);
 memset(m,0,64);m[0]=f32(1-f32(yy+zz));m[1]=f32(xy+zw);m[2]=f32(xz-yw);
 m[4]=f32(xy-zw);m[5]=f32(1-f32(xx+zz));m[6]=f32(yz+xw);
 m[8]=f32(xz+yw);m[9]=f32(yz-xw);m[10]=f32(1-f32(xx+yy));m[15]=1;
}
static void multiply(const float a[16],const float b[16],float out[16]){
 for(unsigned r=0;r<4;r++)for(unsigned c=0;c<4;c++)out[r*4+c]=fmaf(a[r*4+3],b[12+c],fmaf(a[r*4+2],b[8+c],fmaf(a[r*4],b[c],f32(a[r*4+1]*b[4+c]))));
}
static void transform4(const float p[4],const float m[16],float out[4]){
 for(unsigned k=0;k<4;k++)out[k]=fmaf(m[12+k],p[3],fmaf(m[8+k],p[2],fmaf(m[4+k],p[1],f32(m[k]*p[0]))));
}
static void transform3(const float p[3],const float m[16],float out[3],bool translate){
 for(unsigned k=0;k<3;k++){float v=fmaf(m[8+k],p[2],fmaf(m[4+k],p[1],f32(m[k]*p[0])));out[k]=translate?f32(v+m[12+k]):v;}
}
static bool sample(const MwOriginalRigidBody *body,const MwBodyGround2dInput *in,
 MwBodyGround2dProduced *out,const float lever[3],const float arm[3],uint32_t material,
 const float cg[3],float horizontal,float extent,float top){
 float point[3];for(unsigned k=0;k<3;k++)point[k]=f32(lever[k]+body->position[k]);
 float v=fmaf(body->angular_velocity[2],f32(lever[0]-cg[0]),body->velocity[1]);
 v=f32(fmaf(body->angular_velocity[0],f32(lever[2]-cg[2]),-v)*in->seconds);
 if(v<0)v=0;
 float reach=f32(fmaf(horizontal,in->seconds,v)+extent),limit=f32(top-point[1]);
 if(reach<limit)limit=reach;
 if(limit<.25f)limit=.25f;
 out->last_query_position.y_offset=limit;
 int valid=mw_wheel_world_position_update(&out->last_query_position,out->last_query_plane,
  in->triangles,in->triangle_count,point,true,true,in->unknown_surface_key);
 out->queries++;if(valid<0)return false;
 if(valid&&out->last_query_plane[3]>1.0e-6f){
  MwBodyGroundPacket *p=out->packets+out->count++;
  memcpy(p->lever,lever,12);memcpy(p->arm,arm,12);memcpy(p->normal,out->last_query_plane,12);
  p->penetration=out->last_query_plane[3];p->body_surface=material;p->surface=out->last_query_position.surface_key;
  if(p->penetration>out->correction_distance){memcpy(out->correction_normal,p->normal,12);out->correction_distance=p->penetration;}
 }
 return true;
}
bool mw_body_ground2d_produce(const MwOriginalRigidBody *body,const MwBodyGround2dInput *in,MwBodyGround2dProduced *out){
 if(!body||!in||!out||!in->original_geometry_order||!in->original_cache_order||
  (!in->primitives&&in->primitive_count)||(!in->meshes&&in->mesh_count)||
  (!in->triangles&&in->triangle_count)||!in->unknown_surface_key||
  !isfinite(in->seconds)||in->seconds<0||!finite_values(in->dimension,3)||!finite_values(in->ground_plane,4)||
  !finite_values(body->position,3)||!finite_values(body->velocity,3)||!finite_values(body->angular_velocity,3)||
  !finite_values(body->orientation,16)||!finite_values(body->local_cg,3))return false;
 MwBodyGround2dProduced next={0};next.last_query_position=in->owner_position;memcpy(next.last_query_plane,in->ground_plane,16);
 float horizontal=mw_gekko_sqrt_newton1(fmaf(body->velocity[0],body->velocity[0],f32(body->velocity[2]*body->velocity[2])));
 float cg[3],height_vector[3];transform3(body->local_cg,body->orientation,cg,false);
 for(unsigned k=0;k<3;k++)height_vector[k]=f32(body->orientation[4*k+1]*in->dimension[k]);
 float extent=length(height_vector),top=f32(extent+body->position[1]);
 /* Source 8-corner query order: bottom ring then top ring. */
 static const float corners[8][4]={{-1,-1,1,1},{1,-1,1,1},{1,-1,-1,1},{-1,-1,-1,1},{-1,1,1,1},{1,1,1,1},{1,1,-1,1},{-1,1,-1,1}};
 for(size_t i=0;i<in->primitive_count&&next.count<16;i++){
  const MwBodyCollisionShape *p=in->primitives+i;
  if((p->runtime_flags&8)||!(p->runtime_flags&4)||p->kind!=1)continue;
  if(!finite_values(p->quaternion,4)||!finite_values(p->half_extents,3)||!finite_values(p->center,3))return false;
  float local[16],combined[16];matrix(p->quaternion,local);
  for(unsigned row=0;row<3;row++)for(unsigned col=0;col<3;col++)local[4*row+col]=f32(local[4*row+col]*p->half_extents[row]);
  memcpy(local+12,p->center,12);multiply(local,body->orientation,combined);
  for(unsigned j=0;j<8&&next.count<16;j++){
   float lever[4],arm[3];transform4(corners[j],combined,lever);transform3(corners[j],local,arm,true);
   if(!sample(body,in,&next,lever,arm,p->material_key,cg,horizontal,extent,top))return false;
  }
 }
 for(size_t i=0;i<in->mesh_count&&next.count<16;i++){
  const MwBodyGroundMesh *mesh=in->meshes+i;if(mesh->flags&1)continue;
  if(mesh->count>MW_BODY_GROUND2D_MESH_VERTICES||(!mesh->vertices&&mesh->count))return false;
  for(size_t j=0;j<mesh->count&&next.count<16;j++){
   if(!finite_values(mesh->vertices[j],4))return false;
   float lever[4];transform4(mesh->vertices[j],body->orientation,lever);
   if(!sample(body,in,&next,lever,mesh->vertices[j],mesh->material_key,cg,horizontal,extent,top))return false;
  }
 }
 for(unsigned i=1;i<next.count;i++){
  MwBodyGroundPacket p=next.packets[i];unsigned j=i;
  while(j&&p.penetration>next.packets[j-1].penetration){next.packets[j]=next.packets[j-1];j--;}
  next.packets[j]=p;
 }
 if(!finite_values(next.correction_normal,3)||!isfinite(next.correction_distance))return false;
 *out=next;return true;
}
bool mw_body_ground2d_step(MwOriginalRigidBody *body,float mass,const MwVehicleBodySpec *spec,
 const MwBodyGround2dInput *in,MwBodyGroundSurface lookup,void *context,uint32_t entity,
 MwBodyGround2dProduced *produced,MwBodyGroundResult *result){
 if(!body||!lookup||!produced||!result)return false;
 MwBodyGround2dProduced p;if(!mw_body_ground2d_produce(body,in,&p))return false;
 MwOriginalRigidBody next=*body;MwBodyGroundResult response;
 if(mw_body_world_ground(&next,mass,spec,NULL,0,entity,&response)<0)return false;
 for(unsigned i=0;i<p.count;i++){
  MwBodyGroundContact contact={.packet=p.packets[i]};
  if(!lookup(context,p.packets[i].surface,&contact.packet.surface,&contact.surface_ground_friction))return false;
  int hit=mw_body_world_ground(&next,mass,spec,&contact,1,entity,&response);
  if(hit<0)return false;
  if(hit){response.selected_packet=i;break;}
 }
 if(p.correction_distance>0)for(unsigned k=0;k<3;k++)next.position[k]=f32(f32(p.correction_normal[k]*p.correction_distance)+next.position[k]);
 if(!finite_values(next.position,3))return false;
 *body=next;*produced=p;*result=response;return true;
}

int mw_body_ground_geometry_open(MwBodyGroundGeometry *out,const void *bounds,size_t bytes,
 uint32_t model,const float pad[3],MwBodyGroundSurface material,void *context){
 if(!out||!material||!pad||!finite_values(pad,3))return -1;
 MwBodyCollisionCompound compound;if(mw_body_collision_compound_open(bounds,bytes,model,&compound)<0)return -1;
 MwBodyCollisionBound root;if(mw_body_collision_bound(&compound,0,&root)<0)return -1;
 if(!root.child_count)return MW_BODY_SHAPE_ROOT_PATH_REQUIRED;
 MwBodyGroundGeometry next={.model_key=model};
 for(unsigned i=0;i<root.child_count;i++){
  unsigned index=(unsigned)root.first_child+i;MwBodyCollisionBound b;MwBodyCollisionShape p;
  if(mw_body_collision_bound(&compound,index,&b)<0)return -1;
  if(b.source_flags&32)continue;
  int made=mw_body_collision_primitive(&b,pad,&p);if(made<0)return -1;
  if(made){
   if(next.primitive_count==MW_BODY_GROUND_GEOMETRY_PRIMITIVES)return MW_BODY_SHAPE_CAPACITY;
   float ignored;if(!material(context,p.material_key,&p.material_key,&ignored))return -1;
   p.bound_index=(uint16_t)index;
   if(p.kind==2){memmove(next.primitives+1,next.primitives,next.primitive_count*sizeof(p));next.primitives[0]=p;}
   else next.primitives[next.primitive_count]=p;
   next.primitive_count++;
   float radius=f32(length(p.half_extents)+length(p.center));if(!isfinite(radius))return -1;
   if(radius>next.primitive_radius)next.primitive_radius=radius;
  }
  if(b.source_flags&16){
   if(b.mesh_index<0)return -1;
   if(next.mesh_count==MW_BODY_GROUND_GEOMETRY_MESHES)return MW_BODY_SHAPE_CAPACITY;
   unsigned count=mw_body_collision_mesh_count(&compound,(unsigned)b.mesh_index);
   if(count>MW_BODY_GROUND2D_MESH_VERTICES)return MW_BODY_SHAPE_CAPACITY;
   unsigned at=next.mesh_count++;MwBodyGroundMesh *mesh=next.meshes+at;
   mesh->count=count;mesh->material_key=b.material_key;mesh->flags=2;
   float ignored;if(!material(context,b.material_key,&mesh->material_key,&ignored))return -1;
   next.mesh_tokens[at]=b.token;
   for(unsigned j=0;j<count;j++)if(mw_body_collision_mesh_vertex(&compound,(unsigned)b.mesh_index,j,next.vertices[at][j])<0)return -1;
  }
 }
 if(!next.primitive_count&&!next.mesh_count)return MW_BODY_SHAPE_ROOT_PATH_REQUIRED;
 *out=next;
 for(unsigned i=0;i<out->mesh_count;i++)out->meshes[i].vertices=(const float (*)[4])out->vertices[i];
 return 0;
}
