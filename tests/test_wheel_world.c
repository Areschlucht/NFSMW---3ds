#include "mw_wheel_world.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static MwWheelWorldTriangle face(float y,uint32_t key,uint8_t attributes) {
 MwWheelWorldTriangle t={.point0={-10,y,-10},.point1={10,y,-10},.point2={0,y,10},.surface_key=key,.attributes=attributes};return t;
}
int main(void) {
 MwWheelWorldPosition p={0};float plane[4]={0};float point[3]={0,.3f,0};
 MwWheelWorldTriangle triangles[2]={face(0,1,0),face(.2f,2,0)};
 assert(mw_wheel_world_position_update(&p,plane,triangles,2,point,false,true,9)==1);
 assert(p.surface_key==1&&plane[1]==.9999f&&plane[3]<0);
 /* Original first solid triangle wins even with another surface closer. */
 p=(MwWheelWorldPosition){0};triangles[0].attributes=4;
 assert(mw_wheel_world_position_update(&p,plane,triangles,2,point,false,true,9)==1&&p.surface_key==2);
 /* Cached containing face can remain when candidate list is empty. */
 assert(mw_wheel_world_position_update(&p,plane,NULL,0,point,true,true,9)==1&&p.surface_key==2);
 point[0]=100;
 assert(mw_wheel_world_position_update(&p,plane,NULL,0,point,false,true,9)==1&&p.surface_key==9&&(p.flags&0x80000000u));
 assert(mw_wheel_world_position_update(&p,plane,NULL,0,point,false,false,9)==0&&plane[3]==-1);
 /* Source tolerance permits a face less than1m above the raised query. */
 point[0]=0;point[1]=-.5f;p=(MwWheelWorldPosition){0};
 assert(mw_wheel_world_position_update(&p,plane,triangles,1,point,false,true,9)==1);
 point[1]=-1.5f;p=(MwWheelWorldPosition){0};
 assert(mw_wheel_world_position_update(&p,plane,triangles,1,point,false,true,9)==0);
 MwWheelWorldSurface surfaces[]={{1,1,1,1,10},{2,.6f,.7f,6,0},{9,1,1,1,0}};
 MwWheelWorld w={.triangles=triangles,.triangle_count=1,.surfaces=surfaces,.surface_count=3,.body_height=1.5f,.unknown_surface_key=9,.original_cache_order=true};
 w.radii[0]=.35f;MwPhysicsContactVector qpoint={0,.3f,0},velocity={20,-2,5};MwVehicleDynamicsQuery q;
 assert(mw_wheel_world_query(&w,0,&qpoint,&velocity,&q));
 assert(w.wheels[0].position.y_offset==.35f&&w.wheels[0].surface_stick==10&&q.surface_lateral_grip==1);
 triangles[0]=face(0,2,0);
 assert(mw_wheel_world_query(&w,0,&qpoint,&velocity,&q)&&w.wheels[0].sticky_surface_key==1&&q.surface_lateral_grip==1);
 assert(mw_wheel_world_end_frame(&w,10)&&w.wheels[0].surface_stick==0);
 assert(mw_wheel_world_query(&w,0,&qpoint,&velocity,&q)&&w.wheels[0].sticky_surface_key==2&&q.surface_lateral_grip==.6f);
 w.original_cache_order=false;assert(!mw_wheel_world_query(&w,0,&qpoint,&velocity,&q));
 w.original_cache_order=true;triangles[0].surface_key=123;assert(mw_wheel_world_query(&w,0,&qpoint,&velocity,&q)&&w.wheels[0].sticky_surface_key==9);
 /* Initialization uses actual source dt0, cache=false and zero-CG getter
  * path, but does not overwrite the next simulation tick's query policy. */
 for(unsigned i=0;i<4;i++)w.radii[i]=.35f;
 w.seconds=1.0f/60;w.use_cache=true;w.body_height=1.5f;
 triangles[0]=face(0,2,0);
 float matrix[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,.4f,0,1};
 MwPhysicsContactVector mounts[4]={{-.7f,-.1f,1},{.7f,-.1f,1},{-.7f,-.1f,-1},{.7f,-.1f,-1}};
 MwPhysicsContactVector linear={1,0,2},angular={0,1,0},points[4],velocities[4];
 MwVehicleDynamicsQuery queries[4];
 assert(mw_wheel_world_init_positions(&w,matrix,mounts,&linear,&angular,queries,points,velocities));
 assert(w.seconds==1.0f/60&&w.use_cache);
 for(unsigned i=0;i<4;i++) {
  assert(queries[i].present&&w.wheels[i].position.y_offset==.35f);
  assert(points[i].x==mounts[i].x&&points[i].y==.3f&&points[i].z==mounts[i].z);
  assert(velocities[i].x==linear.x+mounts[i].z&&velocities[i].z==linear.z-mounts[i].x);
 }
 /* Failed fourth wheel must not leak the first three staged face updates. */
 MwWheelWorld before=w;w.radii[3]=0;before.radii[3]=0;
 triangles[0].surface_key=1;
 assert(!mw_wheel_world_init_positions(&w,matrix,mounts,&linear,&angular,NULL,NULL,NULL));
 assert(!memcmp(&before,&w,sizeof(w)));
 assert(!mw_wheel_world_end_frame(&w,NAN));
 puts("wheel-world cache, overlap, miss, material and source sticky lifetime: PASS");
}
