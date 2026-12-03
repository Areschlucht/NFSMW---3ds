#include "mw_original_road_walker.h"
#include "mw_original_road_projection.h"
#include "mw_gekko_math.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
static float f32(float v){volatile float r=v;return r;}
static unsigned be16(const unsigned char *p){return (unsigned)p[0]<<8|p[1];}
static bool finite3(const float *v){return isfinite(v[0])&&isfinite(v[1])&&isfinite(v[2]);}
static float dot(const float *a,const float *b){return fmaf(a[2],b[2],f32(f32(a[0]*b[0])+f32(a[1]*b[1])));}
static float length(const float *v){return mw_gekko_sqrt_newton1(dot(v,v));}
static void horizontal_unit(float *v){v[1]=0;float n=length(v);if(n!=0){float inverse=f32(1/n);for(unsigned i=0;i<3;i++)v[i]=f32(v[i]*inverse);}}
static const unsigned char *segment(const MwOriginalRoadNetwork *n,unsigned i){return i<n->segment_count?n->segments+(size_t)i*n->segment_stride:NULL;}
static const unsigned char *node(const MwOriginalRoadNetwork *n,unsigned i){return i<n->node_count?n->nodes+(size_t)i*32:NULL;}
static bool attached(const MwOriginalRoadNetwork *n,unsigned node_id,unsigned current,int *out){
 const unsigned char *p=node(n,node_id);if(!p||p[16]>7)return false;
 *out=-1;for(unsigned i=0;i<p[16];i++){
  unsigned id=be16(p+18+i*2);const unsigned char *s=segment(n,id);if(!s)return false;
  if((int16_t)be16(s+8)!=(int)current&&!(be16(s+10)&1u)){*out=(int)id;break;}
 }return true;
}
static bool snap(const MwOriginalRoadNetwork *n,MwOriginalRoadNav *nav){
 const unsigned char *s=segment(n,nav->route.segment);if(!s)return false;
 MwOriginalRoadBoundContext c={.segment=s,.nav_type=nav->route.nav_type,.lane_type=nav->route.lane_type,
  .node_index=nav->route.node_index,.vehicle_half_width=nav->route.vehicle_half_width};
 for(unsigned i=0;i<2;i++){
  const unsigned char *p=node(n,be16(s+i*2));if(!p)return false;
  for(unsigned j=0;j<3;j++){uint32_t bits=(uint32_t)p[j*4]<<24|(uint32_t)p[j*4+1]<<16|(uint32_t)p[j*4+2]<<8|p[j*4+3];memcpy(&c.node_position[i][j],&bits,4);}
  int id=(int16_t)be16(p+14);c.profile[i]=id<0?n->invalid_profile:(unsigned)id<n->profile_count?n->profiles+(size_t)id*64:NULL;if(!c.profile[i])return false;
 }
 float offset;if(!mw_original_road_snap_lane(&c,nav->geometry.lane_offset,&offset))return false;
 return offset==nav->geometry.lane_offset||mw_original_road_change_lanes(n,nav,offset,0);
}
static void swap(MwOriginalRoadStart *a,MwOriginalRoadStart *b){MwOriginalRoadStart t=*a;*a=*b;*b=t;}
/* Source STLport introsort/final insertion sort, threshold16. Equal costs
   deliberately retain the original partition swaps rather than adding a
   segment tie breaker. */
static void adjust_heap(MwOriginalRoadStart *a,size_t hole,size_t count,MwOriginalRoadStart value){
 size_t top=hole,second=2*(hole+1);
 while(second<count){if(a[second].cost<a[second-1].cost)second--;a[hole]=a[second];hole=second;second=2*(second+1);}
 if(second==count){a[hole]=a[second-1];hole=second-1;}
 while(hole>top){size_t parent=(hole-1)/2;if(!(a[parent].cost<value.cost))break;a[hole]=a[parent];hole=parent;}
 a[hole]=value;
}
static void heap_sort(MwOriginalRoadStart *a,size_t n){
 for(size_t parent=n/2;parent;){parent--;adjust_heap(a,parent,n,a[parent]);}
 while(n>1){MwOriginalRoadStart value=a[n-1];a[n-1]=a[0];adjust_heap(a,0,--n,value);}
}
static void introsort(MwOriginalRoadStart *a,size_t n,unsigned depth){
 while(n>16){
  if(!depth){heap_sort(a,n);return;}depth--;
  float x=a[0].cost,y=a[n/2].cost,z=a[n-1].cost;
  float pivot=x<y?(y<z?y:x<z?z:x):(x<z?x:y<z?z:y);
  size_t first=0,last=n;
  for(;;){while(a[first].cost<pivot)first++;do{last--;}while(pivot<a[last].cost);if(first>=last)break;swap(a+first,a+last);first++;}
  introsort(a+first,n-first,depth);n=first;
 }
}
static void sort_starts(MwOriginalRoadStart *a,size_t n){
 if(!n)return;
 unsigned depth=0;for(size_t m=n;m>1;m>>=1)depth++;introsort(a,n,depth*2);
 for(size_t i=1;i<n;i++){MwOriginalRoadStart value=a[i];size_t j=i;while(j&&value.cost<a[j-1].cost){a[j]=a[j-1];j--;}a[j]=value;}
}
typedef struct {
 const MwOriginalRoadNetwork *network;bool racing;
 float best,ratio,direction[3],near_target[3],far_target[3],start_position[3],base_cost;
 int16_t previous,attached_previous;
 MwOriginalAIPathSpot start,near,output[3];unsigned walks,ends;
 MwOriginalRoadNav *nav_far,*nav_near;MwOriginalRoadCookies *cookies_far,*cookies_near;
 void *helper;size_t helper_bytes;
} Search;
typedef struct {Search search;MwOriginalRoadNav nav[2];MwOriginalRoadCookies cookies[2];uint32_t cells[441];} Workspace;
static size_t helper_offset(void){size_t alignment=_Alignof(max_align_t);return (sizeof(Workspace)+alignment-1)/alignment*alignment;}
size_t mw_original_road_walker_workspace_alignment(void){return _Alignof(max_align_t);}
size_t mw_original_road_walker_workspace_bytes(void){
 size_t a=mw_original_ai_path_workspace_bytes(),b=mw_original_road_project_workspace_bytes();return helper_offset()+(a>b?a:b);
}
static Workspace *workspace_open(void *data,size_t bytes){
 if(!data||(uintptr_t)data%mw_original_road_walker_workspace_alignment()||bytes<mw_original_road_walker_workspace_bytes())return NULL;
 return data;
}
static bool overlap(const void *a,size_t na,const void *b,size_t nb){
 uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;return na&&nb&&(x<=y?y-x<na:x-y<nb);
}
static bool workspace_inputs(void *memory,const float *position,const float *direction,MwOriginalRoadStart *starts,size_t count,MwOriginalAIPathSpot *out,bool *found){
 size_t bytes=mw_original_road_walker_workspace_bytes();
 if(count>SIZE_MAX/sizeof(*starts))return false;
 return !overlap(memory,bytes,position,12)&&!overlap(memory,bytes,direction,12)&&
  !overlap(memory,bytes,starts,count*sizeof(*starts))&&!overlap(memory,bytes,out,3*sizeof(*out))&&
  !overlap(memory,bytes,found,sizeof(*found))&&!overlap(starts,count*sizeof(*starts),out,3*sizeof(*out))&&
  !overlap(starts,count*sizeof(*starts),found,sizeof(*found));
}
static void search_bind(Search *s,Workspace *w,size_t bytes){
 s->nav_far=w->nav;s->nav_near=w->nav+1;s->cookies_far=w->cookies;s->cookies_near=w->cookies+1;
 s->helper=(unsigned char *)w+helper_offset();s->helper_bytes=bytes-helper_offset();
}
#if defined(__GNUC__)
__attribute__((noinline))
#endif
static bool evaluate_end(Search *s,const MwOriginalAIPathSpot *far,bool bad){
 s->ends++;float score=s->base_cost;if(bad)score=f32(score+5);
 if(score>=s->best)return true;
 MwOriginalRoadNav *nav_far=s->nav_far,*nav_near=s->nav_near;
 if(!mw_original_road_construct(nav_far,s->cookies_far)||!mw_original_ai_path_spot_target_work(s->network,far,s->far_target,nav_far,s->cookies_far,s->helper,s->helper_bytes))return false;
 float delta[3];for(unsigned i=0;i<3;i++)delta[i]=f32(nav_far->geometry.position[0][i]-s->start_position[i]);
 horizontal_unit(delta);score=fmaf(f32(1-dot(delta,s->direction)),16,score);if(score>=s->best)return true;
 float target[3];for(unsigned i=0;i<3;i++){
  float p=fmaf(f32(nav_far->geometry.position[0][i]-s->start_position[i]),s->ratio,s->start_position[i]);
  target[i]=fmaf(f32(p-s->near_target[i]),s->ratio,s->near_target[i]);
 }
 if(!mw_original_road_construct(nav_near,s->cookies_near)||!mw_original_ai_path_spot_target_work(s->network,&s->near,target,nav_near,s->cookies_near,s->helper,s->helper_bytes))return false;
 for(unsigned i=0;i<3;i++)delta[i]=f32(nav_near->geometry.position[0][i]-s->start_position[i]);
 horizontal_unit(delta);score=fmaf(f32(1-dot(delta,s->direction)),24,score);
 memcpy(delta,nav_far->geometry.forward,12);horizontal_unit(delta);score=f32(score+f32(f32(1-dot(delta,s->direction))*2));
 if((int16_t)nav_near->route.segment!=s->previous&&(int16_t)nav_near->route.segment!=s->attached_previous)score=f32(score+2);
 if(!isfinite(score))return false;
 if(score<s->best){
  s->best=score;s->output[0]=s->start;
  s->output[1]=(MwOriginalAIPathSpot){(int16_t)nav_near->route.segment,nav_near->route.node_index,nav_near->geometry.parameter,nav_near->geometry.lane_offset};
  s->output[2]=(MwOriginalAIPathSpot){(int16_t)nav_far->route.segment,nav_far->route.node_index,nav_far->geometry.parameter,nav_far->geometry.lane_offset};
 }
 return true;
}
static bool paths(Search *s,MwOriginalAIPathSpot spot,float near_distance,float far_distance,bool inherited_bad){
 s->walks++;
 for(unsigned steps=0;steps<=s->network->segment_count;steps++){
  const unsigned char *road=spot.segment<0?NULL:segment(s->network,(unsigned)spot.segment);if(!road||spot.direction>1)return false;
  unsigned flags=be16(road+10);if((flags&0x40u)&&!spot.direction)return true;
  float distance=f32((float)be16(road+4)*.015259021893143654f);if(distance<=0)return false;
  bool bad=inherited_bad||!!(flags&2u)!=!!(flags&0x20u);
  if(near_distance>0){float t=f32(spot.parameter+f32(near_distance/distance));if(t<=1)s->near=(MwOriginalAIPathSpot){spot.segment,spot.direction,t,0};}
  float t=f32(spot.parameter+f32(far_distance/distance));
  if(t<=1){spot.parameter=t;spot.lane_offset=0;return evaluate_end(s,&spot,bad);}
  float remaining=f32(distance*f32(1-spot.parameter));near_distance=f32(near_distance-remaining);far_distance=f32(far_distance-remaining);
  unsigned junction=be16(road+spot.direction*2);const unsigned char *p=node(s->network,junction);if(!p||p[16]>7)return false;
  int connected;if(!attached(s->network,junction,(unsigned)spot.segment,&connected))return false;
  if(connected>=0){
   const unsigned char *next=segment(s->network,(unsigned)connected);
   spot=(MwOriginalAIPathSpot){(int16_t)be16(next+8),be16(next)==junction,0,0};inherited_bad=bad;continue;
  }
  if(s->ends>9||s->walks>31)return true;
  for(unsigned i=0;i<p[16];i++){
   unsigned id=be16(p+18+i*2);if((int16_t)id==spot.segment)continue;
   const unsigned char *next=segment(s->network,id);if(!next)return false;
   unsigned f=be16(next+10);if((f&0x1000u)||(f&0x2000u)||(s->racing&&!(f&0x8000u)))continue;
   MwOriginalAIPathSpot child={(int16_t)id,be16(next)==junction,0,0};
   if(!paths(s,child,near_distance,far_distance,bad))return false;
   if(s->ends>9||s->walks>31)break;
  }
  return true;
 }
 return false;
}
static bool search_init(Search *s,const MwOriginalRoadNetwork *network,const float position[3],const float direction[3],
 float near_distance,float far_distance,int16_t previous_segment,int16_t previous_node,bool racing){
 if(!network||!network->segments||!network->nodes||!position||!direction||network->segment_stride<22||network->segment_count>32768||
    !finite3(position)||!finite3(direction)||!isfinite(near_distance)||!isfinite(far_distance)||near_distance<=0||far_distance<=0||near_distance>far_distance)return false;
 *s=(Search){.network=network,.racing=racing,.best=FLT_MAX,.ratio=f32(near_distance/far_distance),.previous=previous_segment,.attached_previous=-1};
 memcpy(s->direction,direction,12);float n=length(s->direction);if(n!=0){float inverse=f32(1/n);for(unsigned i=0;i<3;i++)s->direction[i]=f32(s->direction[i]*inverse);}
 for(unsigned i=0;i<3;i++){s->near_target[i]=fmaf(s->direction[i],near_distance,position[i]);s->far_target[i]=fmaf(s->direction[i],far_distance,position[i]);}
 if(previous_segment>=0){const unsigned char *p=segment(network,(unsigned)previous_segment);int id;
  if(!p||previous_node<0||previous_node>1||!attached(network,be16(p+(unsigned)previous_node*2),(unsigned)previous_segment,&id))return false;
  if(id>=0)s->attached_previous=(int16_t)be16(segment(network,(unsigned)id)+8);
 }
 return true;
}
bool mw_original_road_walk_candidates_work(const MwOriginalRoadNetwork *network,MwOriginalRoadStart *starts,size_t count,
 const float position[3],const float direction[3],float near_distance,float far_distance,
 int16_t previous_segment,int16_t previous_node,bool racing,void *memory,size_t bytes,MwOriginalAIPathSpot out[3],bool *found){
 Workspace *w=workspace_open(memory,bytes);Search *s=w?&w->search:NULL;
 if(!w||!out||!found||(count&&!starts)||!workspace_inputs(memory,position,direction,starts,count,out,found)||
    !search_init(s,network,position,direction,near_distance,far_distance,previous_segment,previous_node,racing))return false;
 search_bind(s,w,mw_original_road_walker_workspace_bytes());
 for(size_t i=0;i<count;i++)if(!isfinite(starts[i].cost)||!finite3(starts[i].position)||starts[i].spot.segment<0||starts[i].spot.direction>1||
    !isfinite(starts[i].spot.parameter)||!isfinite(starts[i].spot.lane_offset)||!segment(network,(unsigned)starts[i].spot.segment))return false;
 sort_starts(starts,count);
 for(size_t i=0;i<count&&s->ends<=9&&s->walks<=31&&starts[i].cost<s->best;i++){
  s->base_cost=starts[i].cost;s->start=starts[i].spot;memcpy(s->start_position,starts[i].position,12);
  if(!paths(s,s->start,near_distance,far_distance,false))return false;
 }
 if(s->best<FLT_MAX){memcpy(out,s->output,sizeof(s->output));*found=true;}else *found=false;
 return true;
}
bool mw_original_road_walk_candidates(const MwOriginalRoadNetwork *network,MwOriginalRoadStart *starts,size_t count,
 const float position[3],const float direction[3],float near_distance,float far_distance,
 int16_t previous_segment,int16_t previous_node,bool racing,MwOriginalAIPathSpot out[3],bool *found){
 size_t bytes=mw_original_road_walker_workspace_bytes();void *memory=malloc(bytes);if(!memory)return false;
 bool ok=mw_original_road_walk_candidates_work(network,starts,count,position,direction,near_distance,far_distance,previous_segment,previous_node,racing,memory,bytes,out,found);
 free(memory);return ok;
}
bool mw_original_road_walk(void *context,const float position[3],const float direction[3],float near_distance,float far_distance,
 int16_t previous_segment,int16_t previous_node,bool racing,MwOriginalAIPathSpot out[3],bool *found){
 MwOriginalRoadWalker *w=context;Workspace *work=w?workspace_open(w->workspace,w->workspace_bytes):NULL;Search *s=work?&work->search:NULL;
 if(!w||!w->network||!w->grid||!w->seen||!w->starts||!out||!found||
    !workspace_inputs(w->workspace,position,direction,w->starts,w->start_capacity,out,found)||
    overlap(w->workspace,mw_original_road_walker_workspace_bytes(),w,sizeof(*w))||
    overlap(w->workspace,mw_original_road_walker_workspace_bytes(),w->seen,w->seen_bytes)||
    !work||!search_init(s,w->network,position,direction,near_distance,far_distance,previous_segment,previous_node,racing)||
    w->seen_bytes<(w->network->segment_count+7u)/8u)return false;
 search_bind(s,work,mw_original_road_walker_workspace_bytes());uint32_t *cells=work->cells;size_t cell_count=0,start_count=0;
 if(!mw_original_road_grid_find(w->grid,position,25,cells,441,&cell_count))return false;
 memset(w->seen,0,(w->network->segment_count+7u)/8u);
 for(size_t i=0;i<cell_count;i++){
  const unsigned char *refs;uint32_t count;if(!mw_original_road_grid_segments(w->grid,cells[i],&refs,&count))return false;
  for(size_t j=0;j<count;j++){
   int id=(int16_t)be16(refs+j*4+2);const unsigned char *p=id<0?NULL:segment(w->network,(unsigned)id);if(!p)return false;
   if(!racing||(be16(p+10)&0x8000u))w->seen[(unsigned)id/8]|=(unsigned char)(1u<<((unsigned)id%8));
  }
 }
 MwOriginalRoadNav *nav=work->nav;MwOriginalRoadCookies *cookies=work->cookies;if(!mw_original_road_construct(nav,cookies))return false;
 nav->route.path_type=0;nav->route.lane_type=3;nav->route.nav_type=2;
 for(unsigned i=0;i<w->network->segment_count;i++)if(w->seen[i/8]&(1u<<(i%8))){
  if(start_count>=w->start_capacity||!mw_original_road_project_segment_work(w->network,nav,cookies,(uint16_t)i,position,s->direction,false,s->helper,s->helper_bytes))return false;
  const unsigned char *p=segment(w->network,nav->route.segment);if(!p)return false;
  if((be16(p+10)&0x40u)&&!nav->route.node_index&&!mw_original_road_project_reverse_work(w->network,nav,cookies,false,false,s->helper,s->helper_bytes))return false;
  if(!snap(w->network,nav))return false;
  float dx=f32(position[0]-nav->geometry.position[0][0]),dz=f32(position[2]-nav->geometry.position[0][2]);
  float planar=f32(mw_gekko_sqrt_newton1(fmaf(dx,dx,f32(dz*dz)))-2);if(planar<0)planar=0;
  float vertical=f32(fabsf(f32(position[1]-nav->geometry.position[0][1]))-2);if(vertical<0)vertical=0;
  float cost=fmaf(vertical,3,planar),flat[3];memcpy(flat,nav->geometry.forward,12);horizontal_unit(flat);
  cost=f32(cost+f32(f32(1-dot(s->direction,flat))*2));if(!isfinite(cost))return false;
  MwOriginalRoadStart *start=w->starts+start_count++;start->cost=cost;
  start->spot=(MwOriginalAIPathSpot){(int16_t)nav->route.segment,nav->route.node_index,nav->geometry.parameter,nav->geometry.lane_offset};
  memcpy(start->position,nav->geometry.position[0],12);
 }
 return mw_original_road_walk_candidates_work(w->network,w->starts,start_count,position,direction,near_distance,far_distance,previous_segment,previous_node,racing,w->workspace,w->workspace_bytes,out,found);
}
