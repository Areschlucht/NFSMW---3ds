#include "mw_world_raycast.h"
#include "mw_gekko_math.h"
#include "world_collision_query.h"
#include <math.h>
#include <string.h>
static float f32(float v){volatile float x=v;return x;}
static uint16_t be16(const unsigned char *p){return (uint16_t)((uint16_t)p[0]<<8|p[1]);}
static uint32_t be32(const unsigned char *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static float bf(const unsigned char *p){uint32_t u=be32(p);float f;memcpy(&f,&u,4);return f;}
static bool finite_values(const float *v,unsigned n){for(unsigned k=0;k<n;k++)if(!isfinite(v[k]))return false;return true;}
static float dot(const float a[3],const float b[3]){return fmaf(a[2],b[2],f32(f32(a[0]*b[0])+f32(a[1]*b[1])));}
static float scalar_square(const float v[3]){return fmaf(v[2],v[2],fmaf(v[0],v[0],f32(v[1]*v[1])));}
static void cross(const float a[3],const float b[3],float v[3]){
 v[0]=fmaf(a[1],b[2],-f32(a[2]*b[1]));v[1]=-fmaf(a[0],b[2],-f32(a[2]*b[0]));v[2]=-fmaf(a[1],b[0],-f32(a[0]*b[1]));
}
static void inverse(float m[16]){
 float a[16];memcpy(a,m,64);
 for(unsigned r=0;r<3;r++)for(unsigned c=0;c<3;c++)m[r*4+c]=a[c*4+r];
 for(unsigned k=0;k<3;k++)m[12+k]=f32(fmaf(-a[12],a[k*4],-f32(a[13]*a[k*4+1]))-f32(a[14]*a[k*4+2]));
}
static void vector(const float p[3],const float m[16],float out[3]){
 for(unsigned k=0;k<3;k++)out[k]=f32(fmaf(p[2],m[8+k],fmaf(p[1],m[4+k],f32(p[0]*m[k])))+m[12+k]);
}
int mw_world_raycast_prepare(const float from[4],const float to[4],MwWorldRayQuery *out){
 if(!from||!to||!out||!finite_values(from,4)||!finite_values(to,4))return -1;
 MwWorldRayQuery q;memcpy(q.from,from,16);memcpy(q.to,to,16);float delta[3];
 for(unsigned k=0;k<3;k++)delta[k]=from[k]-to[k];
 q.source_length=mw_gekko_sqrt_newton1(dot(delta,delta));
 if(!isfinite(q.source_length))return -1;
 if(q.source_length==0)return 0;
 if(q.source_length<.01f){float scale=.01f/q.source_length;for(unsigned k=0;k<3;k++){delta[k]=f32(to[k]-from[k]);delta[k]=f32(delta[k]*scale);q.to[k]=f32(from[k]+delta[k]);}}
 *out=q;return 1;
}
int mw_world_raycast_segment_matrix(const float from[3],const float to[3],float out[16]){
 if(!from||!to||!out||!finite_values(from,3)||!finite_values(to,3))return -1;
 float delta[3];bool close=true;for(unsigned k=0;k<3;k++){delta[k]=from[k]-to[k];if(fabsf(delta[k])>=.0001f)close=false;}
 if(close)return 0;
 float m[16]={0},square=scalar_square(delta),root=mw_gekko_sqrt_newton1(square),reciprocal=root==0?root:1.0f/root;
 for(unsigned k=0;k<3;k++)m[4+k]=delta[k]*reciprocal;
 if(fabsf(m[5])>.707f)m[0]=1;else m[1]=1;
 cross(m,m+4,m+8);square=scalar_square(m+8);root=mw_gekko_sqrt_newton1(square);reciprocal=root==0?root:1.0f/root;
 for(unsigned k=0;k<3;k++)m[8+k]=m[8+k]*reciprocal;
 cross(m+4,m+8,m);memcpy(m+12,from,12);m[15]=1;
 if(!finite_values(m,16))return -1;
 memcpy(out,m,64);return 1;
}
static bool identity(const MwWorldCacheEntry *e){const unsigned char *p=e->instance;return p&&!(e->runtime_flags&3)&&bf(p)==1&&bf(p+4)==0&&bf(p+8)==0&&bf(p+32)==0&&bf(p+36)==0&&bf(p+40)==1;}
static float side(const float a[3],const float b[3]){return fmaf(f32(a[0]-b[0]),-b[2],-f32((-b[0])*f32(a[2]-b[2])));}
static float height_zero(const float n[3],const float a[3]){if(n[1]==0)return a[1];return f32(a[1]-f32(fmaf(n[0],-a[0],f32(n[2]*(-a[2])))/n[1]));}
int mw_world_raycast_instance_face(const MwWorldCacheEntry *e,const float frame[16],const float end[3],uint32_t mask,MwWheelWorldTriangle *out,float *gap_out){
 if(!e||!frame||!end||!out||!gap_out||!finite_values(frame,16)||!finite_values(end,3))return -1;
 if(!identity(e))return -4;
 const unsigned char *a=e->asset,*ci=e->instance;if(!a||e->asset_bytes<16)return -1;
 unsigned nodes=be16(a),mesh=be16(a+2),walls=be16(a+6),materials=a[9];
 if(16u+mesh+walls+4u*materials>e->asset_bytes||nodes*16u>mesh)return -1;
 float inv[16],local_to_world[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},combined[16];memcpy(inv,frame,64);inverse(inv);
 for(unsigned k=0;k<3;k++)local_to_world[12+k]=-bf(ci+48+k*4);
 for(unsigned r=0;r<4;r++)for(unsigned k=0;k<4;k++)combined[r*4+k]=fmaf(local_to_world[r*4+3],inv[12+k],fmaf(local_to_world[r*4+2],inv[8+k],fmaf(local_to_world[r*4],inv[k],f32(local_to_world[r*4+1]*inv[4+k]))));
 float start[3],finish[3],delta[3];for(unsigned k=0;k<3;k++){start[k]=f32(frame[12+k]+bf(ci+48+k*4));finish[k]=f32(end[k]+bf(ci+48+k*4));delta[k]=f32(finish[k]-start[k]);}
 float denominator=scalar_square(delta);if(!isfinite(denominator)||denominator<=0)return -1;
 float reciprocal=1.0f/denominator,best=1e38f;bool found=false;MwWheelWorldTriangle selected={0};
 for(unsigned ni=0;ni<nodes;ni++){
  const unsigned char *node=a+16+ni*16;float center[3]={bf(node),bf(node+4),bf(node+8)},offset[3],nearest[3];
  for(unsigned k=0;k<3;k++)offset[k]=f32(center[k]-start[k]);
  float t=f32(fmaf(offset[2],delta[2],fmaf(offset[0],delta[0],f32(offset[1]*delta[1])))*reciprocal);if(t>1)t=1;if(t<0)t=0;
  for(unsigned k=0;k<3;k++){nearest[k]=fmaf(t,delta[k],start[k]);offset[k]=f32(center[k]-nearest[k]);}
  float radius=f32(be16(node+12)*.0625f);if(scalar_square(offset)>=f32(radius*radius))continue;
  size_t at=16u+be16(node+14);if(at+24>16u+mesh)return -1;const unsigned char *strip=a+at;unsigned count=be16(strip+6);if(count<3||at+count*8u>16u+mesh)return -1;
  if(mask&be16(strip+14))continue;
  float vertices[3][3],relative[3][3],strip_best=1e38f;MwWheelWorldTriangle strip_face={0};bool strip_hit=false;
  for(unsigned j=0;j<count;j++){
   unsigned slot=j<2?j:2;const unsigned char *raw=strip+j*8;for(unsigned k=0;k<3;k++)vertices[slot][k]=fmaf((float)(int16_t)be16(raw+2*k),.0078125f,center[k]);
   vector(vertices[slot],combined,relative[slot]);if(j<2)continue;
   float s0=side(relative[0],relative[1]),s1=side(relative[1],relative[2]),s2=side(relative[2],relative[0]);bool contained=s0>0?s1>=0&&s2>=0:s1<=0&&s2<=0;
   if(contained){float normal[3];if(world_collision_ground_query_normal(relative,normal)<0)return -1;float gap=-height_zero(normal,relative[2]);
    if(gap<strip_best&&gap> -1.0f&&!(mask&raw[7])){
     if(raw[6]>=materials)return -1;
     MwWheelWorldTriangle face={0};float *v[3]={face.point0,face.point1,face.point2};for(unsigned q=0;q<3;q++)for(unsigned k=0;k<3;k++)v[q][k]=f32(vertices[q][k]-bf(ci+48+4*k));
     face.surface_index=raw[6];face.attributes=raw[7];face.surface_key=be32(a+16u+mesh+walls+4u*raw[6]);strip_face=face;strip_best=gap;strip_hit=true;
    }
   }
   memcpy(vertices[0],vertices[1],12);memcpy(vertices[1],vertices[2],12);memcpy(relative[0],relative[1],12);memcpy(relative[1],relative[2],12);
  }
  if(strip_hit&&strip_best>0&&strip_best<best){selected=strip_face;best=strip_best;found=true;}
 }
 if(!found)return 0;
 *out=selected;*gap_out=best;return 1;
}
