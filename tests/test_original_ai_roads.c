#include "mw_original_ai_roads.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
typedef struct {unsigned calls;bool fail,found;} Walker;
static bool walk(void *context,const float position[3],const float direction[3],float near,float far,
    int16_t segment,int16_t node,bool racing,MwOriginalAIPathSpot spots[3],bool *found){
    (void)position;(void)segment;(void)node;(void)racing;
    Walker *w=context;w->calls++;assert(direction[2]==1&&near==10&&far==90);
    if(w->fail)return false;
    *found=w->found;
    for(unsigned i=0;i<3;i++)spots[i]=(MwOriginalAIPathSpot){0,1,(float)(i+2)/10,0};
    return true;
}
static void put_float(unsigned char *p,float value){
    uint32_t bits;memcpy(&bits,&value,4);p[0]=(unsigned char)(bits>>24);p[1]=(unsigned char)(bits>>16);p[2]=(unsigned char)(bits>>8);p[3]=(unsigned char)bits;
}
int main(void){
    size_t update_bytes=mw_original_ai_roads_workspace_bytes(),seek_bytes=mw_original_ai_roads_seek_workspace_bytes();
    void *update_work=malloc(update_bytes+mw_original_ai_roads_workspace_alignment());
    void *seek_work=malloc(seek_bytes+mw_original_ai_roads_seek_workspace_alignment());
    assert(update_work&&seek_work);
    unsigned char nodes[64]={0},segment[22]={0},profile[64]={0},invalid[64]={0};
    put_float(nodes+32+8,100);segment[3]=1;nodes[16]=nodes[48]=1;
    MwOriginalRoadNetwork network={.nodes=nodes,.segments=segment,.profiles=profile,.invalid_profile=invalid,
        .node_count=2,.segment_count=1,.profile_count=1,.segment_stride=22};
    MwOriginalAIRoadsState roads={0};roads.current.route.vehicle_half_width=roads.future.route.vehicle_half_width=1;
    roads.current_cookies.cursor=roads.future_cookies.cursor=-1;
    MwOriginalRoadRouteWorld world={.random_seed=123};
    MwOriginalAIRoadsInput input={.source_clock=1,.world_velocity={0,0,10},.forward={0,0,1}};
    Walker owner={.found=true};
    assert(!mw_original_ai_roads_update_work(&network,&roads,&world,&input,walk,&owner,update_work,update_bytes-1)&&!owner.calls);
    assert(!mw_original_ai_roads_update_work(&network,&roads,&world,&input,walk,&owner,(unsigned char *)update_work+1,update_bytes)&&!owner.calls);
    assert(mw_original_ai_roads_update_work(&network,&roads,&world,&input,walk,&owner,update_work,update_bytes));
    assert(owner.calls==1&&roads.last_full_update==1&&roads.current.route.valid&&roads.future.route.valid);
    assert(fabsf(roads.current.geometry.position[0][2]-20)<.0001f&&fabsf(roads.future.geometry.position[0][2]-30)<.0001f);
    assert(fabsf(roads.far_position[2]-40)<.0001f&&roads.previous_segment==0&&roads.previous_node==1);
    MwOriginalAIRoadsState saved=roads;MwOriginalRoadRouteWorld saved_world=world;
    input.source_clock=2;owner.fail=true;
    assert(!mw_original_ai_roads_update_work(&network,&roads,&world,&input,walk,&owner,update_work,update_bytes));
    assert(!memcmp(&roads,&saved,sizeof(roads))&&!memcmp(&world,&saved_world,sizeof(world)));
    owner.fail=false;owner.found=false;
    assert(mw_original_ai_roads_update_work(&network,&roads,&world,&input,walk,&owner,update_work,update_bytes));
    assert(roads.last_full_update==2&&roads.current.geometry.position[0][2]==saved.current.geometry.position[0][2]);
    owner.found=true;input.source_clock=3;
    MwOriginalRaceAISeekState seek={0};MwOriginalRaceAISeekInput seek_input={0};bool refreshed=false;
    unsigned calls=owner.calls;
    assert(!mw_original_ai_roads_seek_work(&network,&roads,&world,&seek,&input,&seek_input,walk,&owner,&refreshed,seek_work,seek_bytes-1)&&owner.calls==calls);
    assert(!mw_original_ai_roads_seek_work(&network,&roads,&world,&seek,&input,&seek_input,walk,&owner,&refreshed,(unsigned char *)seek_work+1,seek_bytes)&&owner.calls==calls);
    assert(mw_original_ai_roads_seek_work(&network,&roads,&world,&seek,&input,&seek_input,walk,&owner,&refreshed,seek_work,seek_bytes));
    assert(refreshed&&seek.last_update==3&&isfinite(seek.position[2]));
    assert(fabsf(roads.current.geometry.position[0][2]-20)<.0001f);
    saved=roads;saved_world=world;MwOriginalRaceAISeekState saved_seek=seek;
    owner.fail=true;input.source_clock=4;refreshed=false;
    assert(!mw_original_ai_roads_seek_work(&network,&roads,&world,&seek,&input,&seek_input,walk,&owner,&refreshed,seek_work,seek_bytes));
    assert(!refreshed&&!memcmp(&roads,&saved,sizeof(roads))&&!memcmp(&world,&saved_world,sizeof(world))&&!memcmp(&seek,&saved_seek,sizeof(seek)));
    size_t path_bytes=mw_original_ai_path_workspace_bytes();void *path_work=malloc(path_bytes+mw_original_ai_path_workspace_alignment());assert(path_work);
    MwOriginalAIPathSpot spot={0,1,.2f,0};MwOriginalRoadNav retained=roads.current;MwOriginalRoadCookies retained_cookies=roads.current_cookies;
    assert(!mw_original_ai_path_spot_target_work(&network,&spot,input.position,&roads.current,&roads.current_cookies,path_work,path_bytes-1));
    assert(!mw_original_ai_path_spot_init_work(&network,&spot,&roads.current,&roads.current_cookies,(unsigned char *)path_work+1,path_bytes));
    assert(!memcmp(&retained,&roads.current,sizeof(retained))&&!memcmp(&retained_cookies,&roads.current_cookies,sizeof(retained_cookies)));
    free(path_work);free(seek_work);free(update_work);return 0;
}
