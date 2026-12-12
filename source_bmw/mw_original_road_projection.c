#include "mw_original_road_projection.h"
#include "mw_original_race_ai.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static float f32(float v){volatile float r=v;return r;}
static unsigned be16(const unsigned char *p){return (unsigned)p[0]<<8|p[1];}
static float befloat(const unsigned char *p){uint32_t b=(uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];float v;memcpy(&v,&b,4);return v;}
static bool finite3(const float v[3]){return isfinite(v[0])&&isfinite(v[1])&&isfinite(v[2]);}
typedef struct {MwOriginalRoadNav nav;MwOriginalRoadCookies cookies;} ProjectionWorkspace;
size_t mw_original_road_project_workspace_bytes(void){return sizeof(ProjectionWorkspace);}
size_t mw_original_road_project_workspace_alignment(void){return _Alignof(ProjectionWorkspace);}
static bool overlap(const void *a,size_t na,const void *b,size_t nb){
 uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;return x<=y?y-x<na:x-y<nb;
}
static bool workspace_valid(void *workspace,size_t bytes,const MwOriginalRoadNav *nav,const MwOriginalRoadCookies *cookies){
 return workspace&&bytes>=sizeof(ProjectionWorkspace)&&(uintptr_t)workspace%_Alignof(ProjectionWorkspace)==0&&
    !overlap(workspace,sizeof(ProjectionWorkspace),nav,sizeof(*nav))&&
    !overlap(workspace,sizeof(ProjectionWorkspace),cookies,sizeof(*cookies));
}
static float dot(const float a[3],const float b[3]){return fmaf(a[2],b[2],f32(f32(a[0]*b[0])+f32(a[1]*b[1])));}
static float length(const float a[3]){return mw_gekko_sqrt_newton1(dot(a,a));}
static void unit(float a[3]){float l=length(a),s=l==0?0:f32(1/l);for(unsigned i=0;i<3;i++)a[i]=f32(a[i]*s);}
static void subtract(const float a[3],const float b[3],float out[3]){for(unsigned i=0;i<3;i++)out[i]=f32(a[i]-b[i]);}
static bool context(const MwOriginalRoadNetwork *n,const MwOriginalRoadNav *nav,uint16_t segment,unsigned node,MwOriginalRoadBoundContext *c){
 if(!n||!n->segments||!n->nodes||!n->profiles||n->segment_stride<22||segment>=n->segment_count||node>1)return false;
 const unsigned char *s=n->segments+(size_t)segment*n->segment_stride;
 *c=(MwOriginalRoadBoundContext){.segment=s,.nav_type=nav->route.nav_type,.lane_type=nav->route.lane_type,.node_index=node,.vehicle_half_width=nav->route.vehicle_half_width};
 for(unsigned i=0;i<2;i++){
  unsigned index=be16(s+i*2);if(index>=n->node_count)return false;
  const unsigned char *p=n->nodes+(size_t)index*32;
  for(unsigned j=0;j<3;j++)c->node_position[i][j]=befloat(p+j*4);
  int profile=(int16_t)be16(p+14);
  c->profile[i]=profile<0?n->invalid_profile:(unsigned)profile<n->profile_count?n->profiles+(size_t)profile*64:NULL;
  if(!c->profile[i]||!finite3(c->node_position[i]))return false;
 }
 return true;
}
static bool rebuild(MwOriginalRoadNav *nav,const MwOriginalRoadBoundContext *c,float start_offset,float end_offset){
 return mw_original_road_set_bound(&nav->geometry,c,end_offset,false)&&
    mw_original_road_set_bound(&nav->geometry,c,start_offset,true)&&
    mw_original_road_set_control(&nav->geometry,c,true)&&
    mw_original_road_set_control(&nav->geometry,c,false)&&
    mw_original_road_rebuild(&nav->geometry,(uint16_t)be16(c->segment+10))&&
    mw_original_road_evaluate(&nav->geometry,(uint16_t)be16(c->segment+10));
}
static bool reset_trail(const MwOriginalRoadNav *nav,MwOriginalRoadCookies *cookies){
 cookies->navigation_index=0;
 if(cookies->present){cookies->count=0;cookies->cursor=-1;}
 return mw_original_road_cookie_update(nav,cookies,3);
}
/* Original GetLinePointIntersect normalizes twice, retains the separate
   distance projection, then normalizes the segment again for the final point. */
static bool line_point(const float nodes[2][3],const float position[3],float out[3],float *parameter){
 float forward[3],delta[3],reverse[3];subtract(nodes[1],nodes[0],forward);unit(forward);
 subtract(position,nodes[0],delta);subtract(position,nodes[0],reverse);
 float distance=length(reverse);unit(delta);distance=f32(distance*dot(forward,delta));
 subtract(nodes[0],nodes[1],reverse);float total=length(reverse);
 if(distance>=total){memcpy(out,nodes[1],12);*parameter=1;return true;}
 if(distance<=0){memcpy(out,nodes[0],12);*parameter=0;return true;}
 unit(forward);
 for(unsigned i=0;i<3;i++)out[i]=f32(nodes[0][i]+f32(forward[i]*distance));
 *parameter=f32(distance/total);return finite3(out)&&isfinite(*parameter);
}
static bool spline_position(const float points[4][3],float parameter,float out[3]){
 MwOriginalRaceAISplineSample sample;
 if(!mw_original_race_ai_spline_sample(points,parameter,&sample))return false;
 memcpy(out,sample.position,12);return true;
}
static bool closest_spline(const MwOriginalRoadBoundContext *c,const float points[4][3],
 const float position[3],float world_step,float closest[3],float *parameter){
 float delta[3],forward[3];subtract(closest,position,delta);
 float encoded=f32((float)be16(c->segment+4)*.015259021893143654f);
 if(encoded<1)encoded=1;
 float step=f32(world_step/encoded);
 subtract(c->node_position[1],c->node_position[0],forward);unit(forward);
 if(dot(forward,delta)>0)step=-step;
 subtract(closest,position,delta);float best=length(delta),at=f32(*parameter+step);
 /* The finite original road lengths make progress; reject malformed inputs
    rather than replacing source stepping with a fitted closest-point solver. */
 unsigned iterations=0;
 while(at>0&&at<1){
  if(++iterations>262144)return false;
  float candidate[3];if(!spline_position(points,at,candidate))return false;
  subtract(candidate,position,delta);float distance=length(delta);
  if(distance>best)break;
  memcpy(closest,candidate,12);*parameter=at;best=distance;
  float next=f32(at+step);if(next==at)return false;at=next;
 }
 return true;
}
bool mw_original_road_project_segment_work(const MwOriginalRoadNetwork *n,MwOriginalRoadNav *state,
 MwOriginalRoadCookies *cookies,uint16_t segment,const float position[3],const float direction[3],bool keep_centre,
 void *workspace,size_t bytes){
 if(!state||!cookies||!position||!direction||!finite3(position)||!finite3(direction)||
    state->route.nav_type==1||state->route.nav_type>3||state->route.lane_type>=8||!isfinite(state->route.vehicle_half_width)||
    !workspace_valid(workspace,bytes,state,cookies)||overlap(workspace,sizeof(ProjectionWorkspace),position,12)||
    overlap(workspace,sizeof(ProjectionWorkspace),direction,12))return false;
 ProjectionWorkspace *w=workspace;w->nav=*state;w->cookies=*cookies;
 MwOriginalRoadNav *next=&w->nav;MwOriginalRoadCookies *trail=&w->cookies;MwOriginalRoadBoundContext c;
 if(!context(n,next,segment,1,&c))return false;
 float closest[3],parameter;
 if(!line_point(c.node_position,position,closest,&parameter))return false;
 unsigned flags=be16(c.segment+10);
 if(flags&0x100){
  float points[4][3];
  if(!mw_original_race_ai_road_spline(c.node_position,c.segment,points)||
     !spline_position(points,parameter,closest)||
     !closest_spline(&c,points,position,1,closest,&parameter)||
     !closest_spline(&c,points,position,.25f,closest,&parameter))return false;
 }
 float forward[3];subtract(c.node_position[1],c.node_position[0],forward);unit(forward);
 bool reverse=next->route.race_filter?!(flags&4):dot(direction,forward)<0;
 next->dead_end=false;next->route.valid=true;next->route.segment=segment;
 next->route.node_index=reverse?0:1;
 next->geometry.parameter=reverse?fabsf(f32(1-parameter)):parameter;
 next->geometry.from_lane_offset=next->geometry.lane_offset=next->geometry.to_lane_offset=0;next->route.lane_offset=0;
 c.node_index=next->route.node_index;
 if(!rebuild(next,&c,0,0))return false;
 if(!keep_centre){
  memcpy(forward,next->geometry.forward,12);unit(forward);
  float delta[3];subtract(position,next->geometry.position[0],delta);
  float offset=fmaf(delta[0],forward[2],-f32(forward[0]*delta[2]));
  next->geometry.from_lane_offset=next->geometry.lane_offset=next->geometry.to_lane_offset=offset;
  next->route.lane_offset=offset;
  if(!rebuild(next,&c,offset,offset))return false;
 }
 if(!reset_trail(next,trail))return false;
 *state=*next;*cookies=*trail;return true;
}
bool mw_original_road_project_segment(const MwOriginalRoadNetwork *n,MwOriginalRoadNav *state,
 MwOriginalRoadCookies *cookies,uint16_t segment,const float position[3],const float direction[3],bool keep_centre){
 ProjectionWorkspace workspace;
 return mw_original_road_project_segment_work(n,state,cookies,segment,position,direction,keep_centre,&workspace,sizeof(workspace));
}
bool mw_original_road_project_reverse_work(const MwOriginalRoadNetwork *n,MwOriginalRoadNav *state,
 MwOriginalRoadCookies *cookies,bool filter_global,bool on_race_path,void *workspace,size_t bytes){
 if(!state||!cookies||!workspace_valid(workspace,bytes,state,cookies))return false;
 if(state->route.race_filter&&filter_global&&!on_race_path&&(state->route.path_type==2||state->route.path_type==4))return true;
 ProjectionWorkspace *w=workspace;w->nav=*state;w->cookies=*cookies;
 MwOriginalRoadNav *next=&w->nav;MwOriginalRoadCookies *trail=&w->cookies;MwOriginalRoadBoundContext c;
 if(next->route.node_index>1||!isfinite(next->geometry.parameter)||!isfinite(next->geometry.lane_offset))return false;
 next->route.node_index^=1;next->geometry.parameter=f32(1-next->geometry.parameter);
 if(!context(n,next,next->route.segment,next->route.node_index,&c)||
    !rebuild(next,&c,next->geometry.lane_offset,next->geometry.lane_offset)||!reset_trail(next,trail))return false;
 *state=*next;*cookies=*trail;return true;
}
bool mw_original_road_project_reverse(const MwOriginalRoadNetwork *n,MwOriginalRoadNav *state,
 MwOriginalRoadCookies *cookies,bool filter_global,bool on_race_path){
 ProjectionWorkspace workspace;
 return mw_original_road_project_reverse_work(n,state,cookies,filter_global,on_race_path,&workspace,sizeof(workspace));
}
bool mw_original_road_project_snap(const MwOriginalRoadNetwork *n,const MwOriginalRoadNav *nav,float requested,float *out){
 if(!nav||!out)return false;
 MwOriginalRoadBoundContext c;
 return context(n,nav,nav->route.segment,nav->route.node_index,&c)&&mw_original_road_snap_lane(&c,requested,out);
}
