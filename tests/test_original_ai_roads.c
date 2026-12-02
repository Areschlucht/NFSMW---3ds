#include "mw_original_ai_roads.h"
#include <assert.h>
#include <math.h>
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
    unsigned char nodes[64]={0},segment[22]={0},profile[64]={0},invalid[64]={0};
    put_float(nodes+32+8,100);segment[3]=1;nodes[16]=nodes[48]=1;
    MwOriginalRoadNetwork network={.nodes=nodes,.segments=segment,.profiles=profile,.invalid_profile=invalid,
        .node_count=2,.segment_count=1,.profile_count=1,.segment_stride=22};
    MwOriginalAIRoadsState roads={0};roads.current.route.vehicle_half_width=roads.future.route.vehicle_half_width=1;
    roads.current_cookies.cursor=roads.future_cookies.cursor=-1;
    MwOriginalRoadRouteWorld world={.random_seed=123};
    MwOriginalAIRoadsInput input={.source_clock=1,.world_velocity={0,0,10},.forward={0,0,1}};
    Walker owner={.found=true};
    assert(mw_original_ai_roads_update(&network,&roads,&world,&input,walk,&owner));
    assert(owner.calls==1&&roads.last_full_update==1&&roads.current.route.valid&&roads.future.route.valid);
    assert(fabsf(roads.current.geometry.position[0][2]-20)<.0001f&&fabsf(roads.future.geometry.position[0][2]-30)<.0001f);
    assert(fabsf(roads.far_position[2]-40)<.0001f&&roads.previous_segment==0&&roads.previous_node==1);
    MwOriginalAIRoadsState saved=roads;MwOriginalRoadRouteWorld saved_world=world;
    input.source_clock=2;owner.fail=true;
    assert(!mw_original_ai_roads_update(&network,&roads,&world,&input,walk,&owner));
    assert(!memcmp(&roads,&saved,sizeof(roads))&&!memcmp(&world,&saved_world,sizeof(world)));
    owner.fail=false;owner.found=false;
    assert(mw_original_ai_roads_update(&network,&roads,&world,&input,walk,&owner));
    assert(roads.last_full_update==2&&roads.current.geometry.position[0][2]==saved.current.geometry.position[0][2]);
    owner.found=true;input.source_clock=3;
    MwOriginalRaceAISeekState seek={0};MwOriginalRaceAISeekInput seek_input={0};bool refreshed=false;
    assert(mw_original_ai_roads_seek(&network,&roads,&world,&seek,&input,&seek_input,walk,&owner,&refreshed));
    assert(refreshed&&seek.last_update==3&&isfinite(seek.position[2]));
    assert(fabsf(roads.current.geometry.position[0][2]-20)<.0001f);
    saved=roads;saved_world=world;MwOriginalRaceAISeekState saved_seek=seek;
    owner.fail=true;input.source_clock=4;refreshed=false;
    assert(!mw_original_ai_roads_seek(&network,&roads,&world,&seek,&input,&seek_input,walk,&owner,&refreshed));
    assert(!refreshed&&!memcmp(&roads,&saved,sizeof(roads))&&!memcmp(&world,&saved_world,sizeof(world))&&!memcmp(&seek,&saved_seek,sizeof(seek)));
    return 0;
}
