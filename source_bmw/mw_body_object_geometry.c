#include "mw_body_object_collision.h"
#include "mw_gekko_math.h"
#include <math.h>
static bool valid(const MwVehicleWorldGeometry *g){
 if(g->shape>2)return false;
 const float *v=(const float *)g;
 for(unsigned k=0;k<39;k++)if(!isfinite(v[k]))return false;
 for(unsigned k=0;k<3;k++)if(!isfinite(g->delta[k])||g->dimension[k]<0)return false;
 return true;
}
/* Original8008A4B8. The coincident-centre branch really overwrites point.x
   three times; preserve that source behavior rather than repair the game. */
static int sphere_sphere(const MwVehicleWorldGeometry *a,
 const MwVehicleWorldGeometry *b,MwVehicleWorldGeometry *out){
 float delta[3];for(unsigned k=0;k<3;k++)delta[k]=a->position[k]-b->position[k];
 float square=fmaf(delta[2],delta[2],(delta[0]*delta[0])+(delta[1]*delta[1]));
 float distance=mw_gekko_sqrt_newton1(square);
 float radii=a->dimension[0]+b->dimension[0];
 if(distance==0){
  out->collision_normal[2]=0;out->collision_normal[0]=0;out->collision_normal[1]=-1;
  out->collision_point[0]=a->position[0];
  out->collision_point[0]=a->position[1]+a->dimension[0];
  out->collision_point[0]=a->position[2];out->overlap=-a->dimension[0];
 }else{
  if(distance>=radii)return 0;
  float inverse=1.0f/mw_gekko_sqrt_newton1(square);
  for(unsigned k=0;k<3;k++)out->collision_normal[k]=delta[k]*inverse;
  out->overlap=distance-radii;
  float scale=b->dimension[0]+out->overlap;
  for(unsigned k=0;k<3;k++){
   float offset=out->collision_normal[k]*scale;
   out->collision_point[k]=offset+b->position[k];
  }
 }
 if(out!=a){for(unsigned k=0;k<3;k++)out->collision_normal[k]=-out->collision_normal[k];out->penetrates_other=0;}
 else out->penetrates_other=1;
 return 1;
}
int mw_body_object_intersection(const MwVehicleWorldGeometry *a,
 const MwVehicleWorldGeometry *b,MwVehicleWorldGeometry *out){
 if(!a||!b||!out||!valid(a)||!valid(b))return -1;
 MwVehicleWorldGeometry aa=*a,bb=*b,independent=*out;
 MwVehicleWorldGeometry *result=out==a?&aa:out==b?&bb:&independent;
 result->collision_point[3]=0;result->collision_normal[3]=0;
 result->overlap=-100000.0f;result->penetrates_other=0;
 int hit;
 if(aa.shape==0||bb.shape==0)hit=0;
 else if(aa.shape==2&&bb.shape==2)hit=sphere_sphere(&aa,&bb,result);
 else if(aa.shape==1&&bb.shape==2)hit=mw_vehicle_world_intersection(&bb,&aa,result);
 else hit=mw_vehicle_world_intersection(&aa,&bb,result);
 if(hit<0)return -1;
 if(!valid(result)||!isfinite(result->overlap))return -1;
 *out=*result;return hit;
}
