#include "mw_world_position_global.h"
#include "world_collision_query.h"
#include <math.h>
#include <string.h>
static float f32(float v){volatile float x=v;return x;}
static uint16_t be16(const unsigned char *p){return (uint16_t)((uint16_t)p[0]<<8|p[1]);}
static uint32_t be32(const unsigned char *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static float bf(const unsigned char *p){uint32_t u=be32(p);float f;memcpy(&f,&u,4);return f;}
static bool finite3(const float *p){return p&&isfinite(p[0])&&isfinite(p[1])&&isfinite(p[2]);}
static float side(const float a[3],const float b[3],const float p[3]){
 return fmaf(f32(a[0]-b[0]),f32(p[2]-b[2]),-f32(f32(p[0]-b[0])*f32(a[2]-b[2])));
}
static bool inside(const MwWheelWorldTriangle *t,const float p[3]){
 float a=side(t->point0,t->point1,p),b=side(t->point1,t->point2,p),c=side(t->point2,t->point0,p);
 return a>0?b>=0&&c>=0:b<=0&&c<=0;
}
static bool identity(const MwWorldCacheEntry *e){
 const unsigned char *p=e->instance;
 return p&&!(e->runtime_flags&3)&&bf(p)==1&&bf(p+4)==0&&bf(p+8)==0&&
  bf(p+32)==0&&bf(p+36)==0&&bf(p+40)==1;
}
static int list_for_point(MwWorldPositionGlobal *g,const float p[3],MwWorldCacheList *list){
 if(!g||!g->grid||!g->candidates||(!g->scratch&&g->scratch_capacity)||!g->unknown_surface_key)return -1;
 int rc;
 if(g->lookup){
  if(g->lookup->candidates!=g->candidates||g->lookup->candidate_count!=g->candidate_count)return -1;
  rc=mw_world_grid_instances_indexed(g->grid,g->lookup,p,0,0,g->scratch,g->scratch_capacity,list);
 }else rc=mw_world_grid_instances(g->grid,g->candidates,g->candidate_count,p,0,0,g->scratch,g->scratch_capacity,list);
 return rc<0?rc:0;
}
static int point_in_instance(const MwWorldCacheEntry *e,const float p[3],MwWheelWorldTriangle *face,float *gap){
 if(!e->instance||!e->asset||e->asset_bytes<16)return -1;
 if(!identity(e))return -4;
 const unsigned char *ci=e->instance,*a=e->asset;
 float local[3],extent[3]={bf(ci+12),bf(ci+20),bf(ci+44)};
 for(unsigned k=0;k<3;k++)local[k]=f32(p[k]+bf(ci+48+4*k));
 WorldCollisionMeshHit hit;int rc=world_collision_mesh_point_below(a,e->asset_bytes,local,extent,0,&hit);
 if(rc<=0)return rc;
 unsigned mi=hit.triangle.material_index,mat=a[9];size_t at=16u+be16(a+2)+be16(a+6);
 if(mi>=mat||at+(size_t)mat*4>e->asset_bytes)return -1;
 MwWheelWorldTriangle f={0};float *v[3]={f.point0,f.point1,f.point2};
 for(unsigned j=0;j<3;j++)for(unsigned k=0;k<3;k++)v[j][k]=f32(hit.triangle.vertices[j][k]-bf(ci+48+4*k));
 f.surface_index=(uint8_t)mi;f.attributes=hit.triangle.attributes;f.surface_key=be32(a+at+mi*4u);
 *face=f;*gap=hit.height_gap;return 1;
}
int mw_world_position_global_find(MwWorldPositionGlobal *g,MwWheelWorldPosition *state,const float point[3],bool cache){
 if(!state||!finite3(point)||!isfinite(state->y_offset))return -1;
 MwWheelWorldPosition next=*state;next.flags=(next.flags&0xffff0000u)|(uint16_t)(next.flags+1u);
 float raised[3]={point[0],f32(point[1]+state->y_offset),point[2]};
 if((state->flags&0x80000000u)&&inside(&state->face,raised)&&cache){*state=next;return 0;}
 MwWorldCacheList list;int rc=list_for_point(g,raised,&list);if(rc<0)return rc;
 next.flags&=0x7fffffffu;float best=1.0e38f;
 for(size_t i=0;i<list.count;i++){
  MwWheelWorldTriangle face;float gap=0;rc=point_in_instance(list.entries+i,raised,&face,&gap);if(rc<0)return rc;
  if(rc&&gap<best){best=gap;next.face=face;next.surface_key=face.surface_key;next.flags|=0x80000000u;}
 }
 *state=next;return 1;
}
int mw_world_position_global_update(MwWorldPositionGlobal *g,MwWheelWorldPosition *state,float plane[4],
 const float point[3],bool cache,bool keep){
 if(!state||!plane||!finite3(plane))return -1;
 MwWheelWorldPosition next=*state;float np[4];memcpy(np,plane,16);bool was=(state->flags&0x80000000u)!=0;
 int changed=mw_world_position_global_find(g,&next,point,cache);if(changed<0)return changed;
 if(!(next.flags&0x80000000u)){
  if(!g||!g->unknown_surface_key)return -1;
  next.surface_key=g->unknown_surface_key;
  if(keep&&was)next.flags|=0x80000000u;
  else{np[3]=-1;*state=next;memcpy(plane,np,16);return 0;}
 }
 if(changed){float vertices[3][3];memcpy(vertices[0],next.face.point0,12);memcpy(vertices[1],next.face.point1,12);memcpy(vertices[2],next.face.point2,12);
  if(world_collision_ground_query_normal(vertices,np)<0)return -1;
 }
 float dx=f32(next.face.point0[0]-point[0]),dy=f32(next.face.point0[1]-point[1]),dz=f32(next.face.point0[2]-point[2]);
 np[3]=fmaf(dz,np[2],fmaf(dx,np[0],f32(dy*np[1])));
 if(!isfinite(np[3]))return -1;
 *state=next;memcpy(plane,np,16);return 1;
}
static int selected_height(const MwWheelWorldPosition *state,const float point[3],float *height,float normal[3]){
 if(!(state->flags&0x80000000u))return 0;
 float v[3][3],n[3];memcpy(v[0],state->face.point0,12);memcpy(v[1],state->face.point1,12);memcpy(v[2],state->face.point2,12);
 if(world_collision_ground_query_normal(v,n)<0)return -1;
 float h=v[0][1];if(n[1]!=0)h=f32(h-f32(fmaf(n[0],f32(point[0]-v[0][0]),f32(n[2]*f32(point[2]-v[0][2])))/n[1]));
 if(!isfinite(h))return -1;
 *height=h;if(normal)memcpy(normal,n,12);return 1;
}
static float dot3(const float a[3],const float b[3]){
 return fmaf(a[2],b[2],f32(f32(a[0]*b[0])+f32(a[1]*b[1])));
}
static float plane_y(const float n[3],const float a[3],const float p[3]){
 if(n[1]==0)return a[1];
 float z=f32(n[2]*f32(p[2]-a[2]));return f32(a[1]-f32(fmaf(n[0],f32(p[0]-a[0]),z)/n[1]));
}
/* Static identity-CI specialization of original802F0818/802EFCB0 for the
   rigorous query's strictly vertical segment. Original segment-space basis
   is diag(1,-1,-1); local-to-segment translations and node sphere admission
   retain their source arithmetic, including separate final ScaleAdd. */
static int vertical_instance(const MwWorldCacheEntry *e,const float start[3],const float end[3],MwWheelWorldTriangle *out,float *best_gap){
 if(!identity(e))return -4;
 const unsigned char *a=e->asset,*ci=e->instance;if(!a||e->asset_bytes<16)return -1;
 unsigned nodes=be16(a),mesh=be16(a+2),walls=be16(a+6),materials=a[9];
 if(16u+mesh+walls+4u*materials>e->asset_bytes||nodes*16u>mesh)return -1;
 float ls[3],le[3],delta[3],translation[3];
 for(unsigned k=0;k<3;k++){
  float t=bf(ci+48+k*4);ls[k]=f32(start[k]+t);le[k]=f32(end[k]+t);delta[k]=f32(le[k]-ls[k]);
  /* Original matrix multiplication starts with rounded Y product, fuses X,
     then Z and W. Identity inverse translations produce this sum. */
  translation[k]=k==0?f32(-t-start[k]):f32(t+start[k]);
 }
 float den=fmaf(delta[2],delta[2],fmaf(delta[0],delta[0],f32(delta[1]*delta[1])));
 if(!isfinite(den)||den<=0)return -1;
 float inverse=f32(1/den),best=1.0e38f;int hit=0;
 for(unsigned ni=0;ni<nodes;ni++){
  const unsigned char *node=a+16+ni*16;float center[3]={bf(node),bf(node+4),bf(node+8)},d[3],nearest[3];
  for(unsigned k=0;k<3;k++)d[k]=f32(center[k]-ls[k]);
  float t=f32(fmaf(d[2],delta[2],fmaf(d[0],delta[0],f32(d[1]*delta[1])))*inverse);
  if(t>1)t=1;
  if(t<0)t=0;
  for(unsigned k=0;k<3;k++){nearest[k]=fmaf(t,delta[k],ls[k]);d[k]=f32(center[k]-nearest[k]);}
  float squared=fmaf(d[2],d[2],fmaf(d[0],d[0],f32(d[1]*d[1]))),radius=f32(be16(node+12)*.0625f);
  if(squared>=f32(radius*radius))continue;
  size_t at=16u+be16(node+14);if(at+24>16u+mesh)return -1;
  const unsigned char *strip=a+at;unsigned count=be16(strip+6);if(count<3||at+(size_t)count*8>16u+mesh)return -1;
  float source[3][3],relative[3][3],strip_best=1.0e38f;MwWheelWorldTriangle strip_face={0};bool strip_hit=false;
  for(unsigned j=0;j<count;j++){
   unsigned slot=j<2?j:2;const unsigned char *raw=strip+j*8;
   for(unsigned k=0;k<3;k++){
    source[slot][k]=fmaf((float)(int16_t)be16(raw+2*k),.0078125f,center[k]);
    relative[slot][k]=f32((k==0?source[slot][k]:-source[slot][k])+translation[k]);
   }
   if(j<2)continue;
   float zero[3]={0};float s0=side(relative[0],relative[1],zero),s1=side(relative[1],relative[2],zero),s2=side(relative[2],relative[0],zero);
   bool contained=s0>0?s1>=0&&s2>=0:s1<=0&&s2<=0;
   if(contained){
    float normal[3];if(world_collision_ground_query_normal(relative,normal)<0)return -1;
    float gap=-plane_y(normal,relative[2],zero);
    if(gap> -1.0f&&gap<strip_best){
     if(raw[6]>=materials)return -1;
     MwWheelWorldTriangle face={0};float *v[3]={face.point0,face.point1,face.point2};
     for(unsigned q=0;q<3;q++)for(unsigned k=0;k<3;k++)v[q][k]=f32(source[q][k]-bf(ci+48+4*k));
     face.surface_index=raw[6];face.attributes=raw[7];face.surface_key=be32(a+16u+mesh+walls+4u*raw[6]);
     strip_face=face;strip_best=gap;strip_hit=true;
    }
   }
   memcpy(source[0],source[1],12);memcpy(source[1],source[2],12);
   memcpy(relative[0],relative[1],12);memcpy(relative[1],relative[2],12);
  }
  if(strip_hit&&strip_best>0&&strip_best<best){*out=strip_face;best=strip_best;hit=1;}
 }
 if(hit)*best_gap=best;
 return hit;
}
static int rigorous_segment(MwWorldPositionGlobal *g,const float point[3],float *height,float normal[3]){
 float start[3]={point[0],f32(point[1]-2),point[2]},end[3]={point[0],f32(point[1]+1000),point[2]};
 MwWorldCacheList list;int rc=list_for_point(g,point,&list);if(rc<0)return rc;
 MwWheelWorldTriangle face={0};bool found=false;float best=1.0e38f;
 for(size_t i=0;i<list.count;i++){
  MwWheelWorldTriangle f;float gap=0;rc=vertical_instance(list.entries+i,start,end,&f,&gap);if(rc<0)return rc;
  if(rc&&gap<best){face=f;best=gap;found=true;}
 }
 if(!found)return 0;
 float v[3][3],n[3];memcpy(v[0],face.point0,12);memcpy(v[1],face.point1,12);memcpy(v[2],face.point2,12);
 if(world_collision_ground_query_normal(v,n)<0)return -1;
 float a[3],d[3];for(unsigned k=0;k<3;k++){a[k]=f32(v[0][k]-start[k]);d[k]=f32(end[k]-start[k]);}
 float denominator=dot3(n,d);if(denominator==0)return 0;
 float t=f32(dot3(n,a)/denominator);if(t<0||t>1)return 0;
 float h=f32(f32(d[1]*t)+start[1]);if(!isfinite(h))return -1;
 *height=h;if(normal)for(unsigned k=0;k<3;k++)normal[k]=-n[k];return 1;
}
int mw_world_position_global_height(MwWorldPositionGlobal *g,const float point[3],bool rigorous,float *height,float normal[3]){
 if(!height||!finite3(point))return -1;
 MwWheelWorldPosition state={.y_offset=.025f};int rc=mw_world_position_global_find(g,&state,point,true);if(rc<0)return rc;
 rc=selected_height(&state,point,height,normal);if(rc||!rigorous)return rc;
 return rigorous_segment(g,point,height,normal);
}
bool mw_world_position_global_placement_begin(MwWorldPositionGlobal *g,float height){
 if(!g||!isfinite(height)||height<0)return false;
 g->placement_position=(MwWheelWorldPosition){.y_offset=height};g->placement_started=true;return true;
}
bool mw_world_position_global_placement_height(void *context,const float point[3],bool rigorous,bool source_bool,bool *hit,float *height){
 if(!hit||!height)return false;
 MwWorldPositionGlobal *g=context;int rc;
 if(rigorous)rc=mw_world_position_global_height(g,point,true,height,NULL);
 else{if(!g||!g->placement_started)return false;
  rc=mw_world_position_global_find(g,&g->placement_position,point,source_bool);
  if(rc>=0)rc=selected_height(&g->placement_position,point,height,NULL);
 }
 if(rc<0)return false;
 *hit=rc!=0;return true;
}
