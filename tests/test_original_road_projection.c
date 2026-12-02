#include "mw_original_road_projection.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
static void put_float(unsigned char *p,float value){uint32_t b;memcpy(&b,&value,4);p[0]=(unsigned char)(b>>24);p[1]=(unsigned char)(b>>16);p[2]=(unsigned char)(b>>8);p[3]=(unsigned char)b;}
int main(void){
 unsigned char nodes[64]={0},segment[22]={0},profiles[64]={0},invalid[64]={0};
 put_float(nodes+32+8,100);segment[3]=1;segment[4]=0x19;segment[5]=0x99;
 segment[18]=(unsigned char)-127;segment[21]=127;
 MwOriginalRoadNetwork network={.nodes=nodes,.segments=segment,.profiles=profiles,.invalid_profile=invalid,
  .node_count=2,.segment_count=1,.profile_count=1,.segment_stride=22};
 MwOriginalRoadNav nav;MwOriginalRoadCookies cookies;assert(mw_original_road_construct(&nav,&cookies));
 nav.route.nav_type=2;nav.route.lane_type=3;
 const float position[3]={2,0,50},forward[3]={0,0,1};
 assert(mw_original_road_project_segment(&network,&nav,&cookies,0,position,forward,false));
 assert(nav.route.valid&&nav.route.node_index==1&&fabsf(nav.geometry.parameter-.5f)<.0001f);
 assert(fabsf(nav.geometry.lane_offset-2)<.0001f&&fabsf(nav.geometry.position[0][0]-2)<.0001f&&fabsf(nav.geometry.position[0][2]-50)<.0001f);
 assert(mw_original_road_project_segment(&network,&nav,&cookies,0,position,forward,true)&&nav.geometry.lane_offset==0&&nav.geometry.position[0][0]==0);
 assert(mw_original_road_project_reverse(&network,&nav,&cookies,false,false)&&nav.route.node_index==0);
 assert(fabsf(nav.geometry.parameter-.5f)<.0001f);
 nav.route.race_filter=true;nav.route.path_type=2;
 MwOriginalRoadNav before=nav;MwOriginalRoadCookies trail=cookies;
 assert(mw_original_road_project_reverse(&network,&nav,&cookies,true,false)&&!memcmp(&nav,&before,sizeof(nav))&&!memcmp(&cookies,&trail,sizeof(cookies)));
 assert(mw_original_road_project_reverse(&network,&nav,&cookies,true,true)&&nav.route.node_index==1);
 nav.route.race_filter=false;
 /* Failure after source projection/lateral geometry leaves both outputs intact. */
 cookies.cursor=0;cookies.count=0;before=nav;trail=cookies;
 assert(!mw_original_road_project_segment(&network,&nav,&cookies,0,position,forward,false));
 assert(!memcmp(&nav,&before,sizeof(nav))&&!memcmp(&cookies,&trail,sizeof(cookies)));
 cookies.cursor=-1;before=nav;trail=cookies;
 assert(!mw_original_road_project_segment(&network,&nav,&cookies,1,position,forward,false));
 assert(!memcmp(&nav,&before,sizeof(nav))&&!memcmp(&cookies,&trail,sizeof(cookies)));
 float bad_direction[3]={NAN,0,1};assert(!mw_original_road_project_segment(&network,&nav,&cookies,0,position,bad_direction,false));
 assert(!memcmp(&nav,&before,sizeof(nav))&&!memcmp(&cookies,&trail,sizeof(cookies)));
 nav.route.nav_type=1;before=nav;
 assert(!mw_original_road_project_segment(&network,&nav,&cookies,0,position,forward,false));
 assert(!memcmp(&nav,&before,sizeof(nav))&&!memcmp(&cookies,&trail,sizeof(cookies)));
 /* The simulation-facing work entries share one preallocated aligned trial;
    wrapper and work variants must publish the same complete state. */
 size_t bytes=mw_original_road_project_workspace_bytes(),alignment=mw_original_road_project_workspace_alignment();
 void *workspace=malloc(bytes+alignment);assert(workspace&&alignment>1&&(uintptr_t)workspace%alignment==0);
 memset(workspace,0,bytes+alignment);
 nav.route.nav_type=2;cookies.cursor=-1;cookies.count=0;cookies.present=false;
 before=nav;trail=cookies;
 assert(mw_original_road_project_segment(&network,&nav,&cookies,0,position,forward,false));
 assert(mw_original_road_project_segment_work(&network,&before,&trail,0,position,forward,false,workspace,bytes));
 assert(!memcmp(&nav,&before,sizeof(nav))&&!memcmp(&cookies,&trail,sizeof(cookies)));
 assert(mw_original_road_project_reverse(&network,&nav,&cookies,false,false));
 assert(mw_original_road_project_reverse_work(&network,&before,&trail,false,false,workspace,bytes));
 assert(!memcmp(&nav,&before,sizeof(nav))&&!memcmp(&cookies,&trail,sizeof(cookies)));
 before=nav;trail=cookies;
 assert(!mw_original_road_project_segment_work(&network,&nav,&cookies,0,position,forward,false,workspace,bytes-1));
 assert(!mw_original_road_project_reverse_work(&network,&nav,&cookies,false,false,workspace,bytes-1));
 assert(!mw_original_road_project_segment_work(&network,&nav,&cookies,0,position,forward,false,(unsigned char *)workspace+1,bytes));
 assert(!mw_original_road_project_reverse_work(&network,&nav,&cookies,false,false,(unsigned char *)workspace+1,bytes));
 assert(!mw_original_road_project_segment_work(&network,&nav,&cookies,0,position,forward,false,&nav,bytes));
 assert(!mw_original_road_project_reverse_work(&network,&nav,&cookies,false,false,&cookies,bytes));
 memset(workspace,0,bytes+alignment);
 assert(!mw_original_road_project_segment_work(&network,&nav,&cookies,0,workspace,forward,false,workspace,bytes));
 assert(!memcmp(&nav,&before,sizeof(nav))&&!memcmp(&cookies,&trail,sizeof(cookies)));
 cookies.cursor=0;cookies.count=0;before=nav;trail=cookies;
 assert(!mw_original_road_project_segment_work(&network,&nav,&cookies,0,position,forward,false,workspace,bytes));
 assert(!memcmp(&nav,&before,sizeof(nav))&&!memcmp(&cookies,&trail,sizeof(cookies)));
 free(workspace);
 return 0;
}
