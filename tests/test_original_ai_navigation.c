#include "mw_original_ai_navigation.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
typedef struct {unsigned calls,mode;} Owner;
static bool update(void *context,const MwOriginalRoadNetwork *network,MwOriginalRoadNav *current){
    (void)network;Owner *owner=context;owner->calls++;
    current->geometry.lane_offset=2;
    if(owner->mode==1)return false;
    if(owner->mode==2)current->geometry.parameter=NAN;
    if(owner->mode==3)current->route.segment=1;
    return true;
}
static bool update_world(void *context,const MwOriginalRoadNetwork *network,MwOriginalRoadNav *current,MwOriginalRoadRouteWorld *world){
    world->random_seed=456;return update(context,network,current);
}
static void put_float(unsigned char *p,float value){
    uint32_t bits;memcpy(&bits,&value,4);
    p[0]=(unsigned char)(bits>>24);p[1]=(unsigned char)(bits>>16);p[2]=(unsigned char)(bits>>8);p[3]=(unsigned char)bits;
}
int main(void){
    unsigned char nodes[64]={0},segment[22]={0},profile[64]={0},invalid[64]={0};
    put_float(nodes+32+8,100);segment[3]=1;
    MwOriginalRoadNetwork network={.nodes=nodes,.segments=segment,.profiles=profile,.invalid_profile=invalid,
        .node_count=2,.segment_count=1,.profile_count=1,.segment_stride=22};
    MwOriginalRoadNav current={0};current.route.valid=true;current.route.node_index=1;current.geometry.parameter=.5f;
    MwOriginalRoadRouteWorld world={.random_seed=123};
    MwOriginalRaceAISeekState state={.last_update=1,.position={4,5,6}};
    MwOriginalRaceAISeekInput input={.source_clock=1.1f,.current_segment_flags=0xffff};
    Owner owner={0};bool refreshed=true;
    assert(mw_original_ai_navigation_seek(&network,&current,&world,&state,&input,update,&owner,&refreshed));
    assert(!refreshed&&owner.calls==1&&state.last_update==1&&state.position[2]==6&&current.geometry.lane_offset==2);
    input.source_clock=2;
    assert(mw_original_ai_navigation_seek(&network,&current,&world,&state,&input,update,&owner,&refreshed));
    assert(refreshed&&owner.calls==2&&state.last_update==2&&fabsf(state.position[2]-58)<.0001f);
    assert(world.random_seed==123&&current.geometry.parameter==.5f);
    input.source_clock=3;
    MwOriginalRoadNav saved_nav=current;MwOriginalRoadRouteWorld saved_world=world;MwOriginalRaceAISeekState saved_state=state;
    for(unsigned mode=1;mode<=3;mode++){
        owner.mode=mode;refreshed=true;
        assert(!mw_original_ai_navigation_seek(&network,&current,&world,&state,&input,update,&owner,&refreshed));
        assert(refreshed&&!memcmp(&current,&saved_nav,sizeof(current))&&!memcmp(&world,&saved_world,sizeof(world))&&!memcmp(&state,&saved_state,sizeof(state)));
    }
    owner.mode=0;current.route.valid=false;refreshed=true;
    assert(mw_original_ai_navigation_seek(&network,&current,&world,&state,&input,update,&owner,&refreshed));
    assert(!refreshed&&!memcmp(&state,&saved_state,sizeof(state))&&current.geometry.lane_offset==2);
    unsigned calls=owner.calls;input.source_clock=NAN;refreshed=true;
    assert(!mw_original_ai_navigation_seek(&network,&current,&world,&state,&input,update,&owner,&refreshed));
    assert(owner.calls==calls&&refreshed);
    input.source_clock=1.1f;state.last_update=1;owner.mode=0;world.random_seed=123;
    size_t work_bytes=mw_original_ai_navigation_workspace_bytes();void *work=malloc(work_bytes+mw_original_ai_navigation_workspace_alignment());assert(work);
    calls=owner.calls;
    assert(!mw_original_ai_navigation_seek_world_work(&network,&current,&world,&state,&input,update_world,&owner,&refreshed,work,work_bytes-1)&&owner.calls==calls);
    assert(!mw_original_ai_navigation_seek_world_work(&network,&current,&world,&state,&input,update_world,&owner,&refreshed,(unsigned char *)work+1,work_bytes)&&owner.calls==calls);
    assert(mw_original_ai_navigation_seek_world_work(&network,&current,&world,&state,&input,update_world,&owner,&refreshed,work,work_bytes));
    assert(!refreshed&&world.random_seed==456);
    saved_nav=current;saved_world=world;saved_state=state;input.source_clock=3;owner.mode=2;
    assert(!mw_original_ai_navigation_seek_world_work(&network,&current,&world,&state,&input,update_world,&owner,&refreshed,work,work_bytes));
    assert(!memcmp(&current,&saved_nav,sizeof(current))&&!memcmp(&world,&saved_world,sizeof(world))&&!memcmp(&state,&saved_state,sizeof(state)));
    free(work);return 0;
}
