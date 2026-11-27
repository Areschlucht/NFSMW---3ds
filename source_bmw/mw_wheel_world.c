#include "mw_wheel_world.h"
#include "world_collision_query.h"
#include "mw_gekko_math.h"
#include "mw_physics_contact_frame.h"
#include <math.h>
#include <string.h>
_Static_assert(sizeof(MwWheelWorldTriangle)==48,"original face layout");
_Static_assert(sizeof(MwWheelWorldPosition)==60,"original world position layout");
static void vertices(const MwWheelWorldTriangle *t,float v[3][3]) {
 memcpy(v[0],t->point0,12);memcpy(v[1],t->point1,12);memcpy(v[2],t->point2,12);
}
static float side(const float a[3],const float b[3],const float p[3]) {
 float x=p[0]-b[0],z=a[2]-b[2];
 return fmaf(a[0]-b[0],p[2]-b[2],-x*z);
}
static bool inside(const MwWheelWorldTriangle *t,const float p[3]) {
 float a=side(t->point0,t->point1,p),b=side(t->point1,t->point2,p),c=side(t->point2,t->point0,p);
 return a>0 ? b>=0&&c>=0 : b<=0&&c<=0;
}
static int normal(const MwWheelWorldTriangle *t,float n[3]) {float v[3][3];vertices(t,v);return world_collision_ground_query_normal(v,n);}
static float height(const MwWheelWorldTriangle *t,const float n[3],const float p[3]) {
 if(n[1]==0)return t->point0[1];
 float z=n[2]*(p[2]-t->point0[2]);
 return t->point0[1]-fmaf(n[0],p[0]-t->point0[0],z)/n[1];
}
int mw_wheel_world_position_update(MwWheelWorldPosition *s,float plane[4],
 const MwWheelWorldTriangle *tri,size_t count,const float p[3],bool cache,bool keep,uint32_t unknown) {
 if(!s||!plane||(!tri&&count)||!p||!unknown||!isfinite(s->y_offset))return -1;
 for(unsigned i=0;i<3;i++)if(!isfinite(p[i]))return -1;
 bool was=(s->flags&0x80000000u)!=0,old_inside=was&&inside(&s->face,p),recalc=!old_inside;
 s->flags=(s->flags&0xffff0000u)|(uint16_t)(s->flags+1u);
 if(!(old_inside&&cache)) {
  s->flags&=0x7fffffffu;float raised[3]={p[0],p[1]+s->y_offset,p[2]},best=1e38f;
  bool found=false;
  for(size_t i=0;i<count;i++) {
   if(found&&!(s->face.attributes&4))break;
   if(!inside(tri+i,raised))continue;
   float n[3];if(normal(tri+i,n)<0)return -1;
   float gap=raised[1]-height(tri+i,n,raised);
   if(!(gap<best&&gap>-1.0f))continue;
   s->face=tri[i];s->flags|=0x80000000u;s->surface_key=tri[i].surface_key;best=gap;found=true;
  }
 }
 if(!(s->flags&0x80000000u)) {
  s->surface_key=unknown;
  if(keep&&was)s->flags|=0x80000000u;
  else {plane[3]=-1;return 0;}
 }
 if(recalc&&normal(&s->face,plane)<0)return -1;
 float dx=s->face.point0[0]-p[0],dy=s->face.point0[1]-p[1],dz=s->face.point0[2]-p[2];
 plane[3]=fmaf(dz,plane[2],fmaf(dx,plane[0],dy*plane[1]));return 1;
}
static const MwWheelWorldSurface *surface(const MwWheelWorld *w,uint32_t key) {
 for(size_t i=0;i<w->surface_count;i++)if(w->surfaces[i].key==key)return w->surfaces+i;
 return NULL;
}
bool mw_wheel_world_query(void *context,unsigned i,const MwPhysicsContactVector *p,
 const MwPhysicsContactVector *v,MwVehicleDynamicsQuery *out) {
 MwWheelWorld *w=context;
 if(!w||i>=4||!p||!v||!out||!w->original_cache_order||!w->surfaces||
  !isfinite(w->seconds)||w->seconds<0||!isfinite(w->body_height)||w->body_height<=0||
  !isfinite(w->radii[i])||w->radii[i]<=0)return false;
 MwWheelWorldWheel next=w->wheels[i];
 float downward=-v->y*w->seconds;if(downward<0)downward=0;
 float horizontal=mw_gekko_sqrt_newton1(fmaf(v->x,v->x,v->z*v->z));
 float candidate=fmaf(horizontal,w->seconds,downward+w->radii[i]);
 next.position.y_offset=fminf(candidate,w->body_height*.5f);
 float point[3]={p->x,p->y,p->z};
 int hit=mw_wheel_world_position_update(&next.position,next.plane,w->triangles,w->triangle_count,
  point,w->use_cache&&w->previous_compression[i]>0,true,w->unknown_surface_key);
 if(hit<0)return false;
 const MwWheelWorldSurface *fresh=surface(w,next.position.surface_key);
 /* Original802EEFFC resolves every article material through80278C98;
  * missing keys (including0) select the source mUnknown collection. Our
  * NWC preserves unresolved keys, so perform that exact identity lookup here. */
 if(!fresh)fresh=surface(w,w->unknown_surface_key);
 if(!fresh)return false;
 if(next.surface_stick<=0||next.sticky_surface_key==fresh->key) {
  next.sticky_surface_key=fresh->key;next.surface_stick=fresh->stick;
 }
 const MwWheelWorldSurface *held=surface(w,next.sticky_surface_key);if(!held)return false;
 *out=(MwVehicleDynamicsQuery){.present=hit!=0,.normal={next.plane[0],next.plane[1],next.plane[2]},
 .relative_plane_w=next.plane[3],.surface_lateral_grip=held->lateral_grip,
 .surface_drive_grip=held->drive_grip,.surface_rolling_resistance=held->rolling_resistance};
 w->wheels[i]=next;return true;
}
bool mw_wheel_world_init_positions(MwWheelWorld *w,const float matrix[16],
 const MwPhysicsContactVector mounts[4],const MwPhysicsContactVector *linear,
 const MwPhysicsContactVector *angular,MwVehicleDynamicsQuery queries[4],
 MwPhysicsContactVector points[4],MwPhysicsContactVector velocities[4]) {
 if(!w||!matrix||!mounts||!linear||!angular)return false;
 for(unsigned i=0;i<16;i++)if(!isfinite(matrix[i]))return false;
 const float body_values[]={linear->x,linear->y,linear->z,angular->x,angular->y,angular->z};
 for(unsigned i=0;i<6;i++)if(!isfinite(body_values[i]))return false;
 MwWheelWorld next=*w;next.seconds=0;next.use_cache=false;
 MwVehicleDynamicsQuery q[4];MwPhysicsContactVector p[4],v[4],zero={0};
 for(unsigned i=0;i<4;i++) {
  if(!isfinite(mounts[i].x)||!isfinite(mounts[i].y)||!isfinite(mounts[i].z))return false;
  mw_physics_contact_point_velocity(matrix,mounts+i,&zero,linear,angular,p+i,v+i);
  if(!mw_wheel_world_query(&next,i,p+i,v+i,q+i))return false;
 }
 /* Initialization's dt/cache are call arguments, not persistent task policy. */
 memcpy(w->wheels,next.wheels,sizeof(w->wheels));
 if(queries)memcpy(queries,q,sizeof(q));
 if(points)memcpy(points,p,sizeof(p));
 if(velocities)memcpy(velocities,v,sizeof(v));
 return true;
}
bool mw_wheel_world_end_frame(MwWheelWorld *w,float dt) {
 if(!w||!isfinite(dt)||dt<0)return false;
 for(unsigned i=0;i<4;i++) {
  float t=w->wheels[i].surface_stick;
  if(!isfinite(t))return false;
 }
 for(unsigned i=0;i<4;i++) {float t=w->wheels[i].surface_stick;w->wheels[i].surface_stick=t<=0||dt>=t?0:t-dt;}
 return true;
}
static uint16_t be16(const unsigned char *p){return (uint16_t)((uint16_t)p[0]<<8|p[1]);}
static uint32_t be32(const unsigned char *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static float bef(const unsigned char *p){uint32_t b=be32(p);float f;memcpy(&f,&b,4);return f;}
static bool line_near(const float a[3],const float b[3],const float p[3],float squared) {
 float dx=b[0]-a[0],dz=b[2]-a[2],den=fmaf(dx,dx,dz*dz);
 /* Original80307C2C: threshold is source machine epsilon, no segment clamp. */
 float t=0;
 if(den>1.0e-6f)t=fmaf(p[0]-a[0],dx,(p[2]-a[2])*dz)/den;
 float x=p[0]-fmaf(t,dx,a[0]),z=p[2]-fmaf(t,dz,a[2]);
 return fmaf(x,x,z*z)<squared;
}
static bool sphere_face(const MwWheelWorldTriangle *t,const float p[3],float r) {
 const float *a=t->point0,*b=t->point1,*c=t->point2;
 float minx=fminf(a[0],fminf(b[0],c[0])),maxx=fmaxf(a[0],fmaxf(b[0],c[0]));
 float minz=fminf(a[2],fminf(b[2],c[2])),maxz=fmaxf(a[2],fmaxf(b[2],c[2]));
 if(p[0]-r>maxx||p[2]-r>maxz||p[0]+r<minx||p[2]+r<minz)return false;
 float det=fmaf(c[0]-a[0],b[2]-a[2],-(b[0]-a[0])*(c[2]-a[2])),rr=r*r;
 if(!(side(a,b,p)*det>0)&&!line_near(a,b,p,rr))return false;
 if(!(side(b,c,p)*det>0)&&!line_near(b,c,p,rr))return false;
 if(!(side(c,a,p)*det>0)&&!line_near(c,a,p,rr))return false;
 return true;
}
int mw_wheel_world_build_triangles(const MwWorldCacheList *list,const float center[3],
 float radius,MwWheelWorldTriangle *out,size_t capacity,size_t *count) {
 if(count)*count=0;
 if(!list||!list->original_order||!count||(!out&&capacity)||!center||
  !isfinite(radius)||radius<=0||(!list->entries&&list->count))return -1;
 for(unsigned a=0;a<3;a++)if(!isfinite(center[a]))return -1;
 size_t written=0;
 for(size_t k=0;k<list->count;k++) {
  const MwWorldCacheEntry *e=list->entries+k;const unsigned char *ci=e->instance,*asset=e->asset;
  if(!asset)continue;
  if(!ci||e->asset_bytes<16)return -1;
  /* NWC admission currently only allows these original identity instances.
   * Do not silently approximate transformed/dynamic collider data. */
  if((be16(ci+18)&3)||bef(ci)!=1||bef(ci+4)!=0||bef(ci+8)!=0||
   bef(ci+32)!=0||bef(ci+36)!=0||bef(ci+40)!=1)return -1;
  float translation[3]={bef(ci+48),bef(ci+52),bef(ci+56)};
  float local[3]={center[0]+translation[0],center[1]+translation[1],center[2]+translation[2]};
  size_t nodes=be16(asset),mesh=be16(asset+2),edges=be16(asset+6),materials=asset[9];
  size_t material_at=16+mesh+edges;
  if(16+nodes*16>e->asset_bytes||material_at+materials*4>e->asset_bytes)return -1;
  for(size_t j=0;j<nodes;j++) {
   const unsigned char *node=asset+16+j*16;
   float nc[3]={bef(node),bef(node+4),bef(node+8)};
   float dx=nc[0]-local[0],dz=nc[2]-local[2];
   float reach=fmaf((float)be16(node+12),.0625f,radius);
   if(fmaf(dx,dx,dz*dz)>=reach*reach)continue;
   size_t strip=16+be16(node+14);
   if(strip+16>e->asset_bytes)return -1;
   size_t n=be16(asset+strip+6);
   if(n<3||strip+n*8>16+mesh||strip+n*8>e->asset_bytes)return -1;
   float base[3]={nc[0]-translation[0],nc[1]-translation[1],nc[2]-translation[2]};
   float a[3],b[3];
   for(unsigned axis=0;axis<3;axis++) {
    a[axis]=fmaf((float)(int16_t)be16(asset+strip+axis*2),.0078125f,base[axis]);
    b[axis]=fmaf((float)(int16_t)be16(asset+strip+8+axis*2),.0078125f,base[axis]);
   }
   for(size_t v=2;v<n;v++) {
    MwWheelWorldTriangle t={0};memcpy(t.point0,a,12);memcpy(t.point1,b,12);
    const unsigned char *raw=asset+strip+v*8;
    for(unsigned axis=0;axis<3;axis++)t.point2[axis]=fmaf((float)(int16_t)be16(raw+axis*2),.0078125f,base[axis]);
    t.surface_index=raw[6];t.attributes=raw[7];
    if(t.surface_index>=materials)return -1;
    t.surface_key=be32(asset+material_at+t.surface_index*4);
    if(sphere_face(&t,center,radius)) {
     if(written>=capacity)return -2;
     out[written++]=t;
    }
    memcpy(a,b,12);memcpy(b,t.point2,12);
   }
  }
 }
 *count=written;return 0;
}
static uint32_t le32w(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int mw_wheel_world_surfaces_open(const void *data,size_t bytes,MwWheelWorldSurface *out,size_t capacity,size_t *count,uint32_t *unknown) {
 if(count)*count=0;
 if(!data||!out||!count||!unknown||bytes<16)return -1;
 const unsigned char *p=data;uint32_t n=le32w(p+8),u=le32w(p+12);
 if(memcmp(p,"NWS1",4)||le32w(p+4)!=1||!n||!u||n>(bytes-16)/20||bytes!=16+(size_t)n*20)return -1;
 if(n>capacity)return -2;
 uint32_t previous=0;bool found=false;
 for(uint32_t i=0;i<n;i++) {
  uint32_t key=le32w(p+16+i*20);
  if(!key||(i&&key<=previous))return -1;
  previous=key;if(key==u)found=true;
  for(unsigned j=0;j<4;j++){uint32_t b=le32w(p+20+i*20+j*4);float f;memcpy(&f,&b,4);if(!isfinite(f)||f<0)return -1;}
 }
 if(!found)return -1;
 for(uint32_t i=0;i<n;i++) {
  out[i].key=le32w(p+16+i*20);float values[4];
  for(unsigned j=0;j<4;j++){uint32_t b=le32w(p+20+i*20+j*4);memcpy(values+j,&b,4);}
  out[i].lateral_grip=values[0];out[i].drive_grip=values[1];out[i].rolling_resistance=values[2];out[i].stick=values[3];
 }
 *count=n;*unknown=u;return 0;
}
