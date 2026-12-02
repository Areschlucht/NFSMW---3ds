#include "mw_original_ai_navigation.h"
#include <string.h>
typedef struct {
    const MwOriginalRoadNetwork *network;
    MwOriginalRoadNav current,clone;
    MwOriginalRoadCookies cookies;
    MwOriginalRoadRouteWorld world;
    MwOriginalRaceAISeekInput input;
    MwOriginalAIUpdateRoadsWorld update;
    void *context;
    bool constructed;
} SeekTrial;
static bool update_roads(void *context){
    SeekTrial *t=context;
    if(!t->update(t->context,t->network,&t->current,&t->world)||
       t->current.route.segment>=t->network->segment_count)return false;
    const unsigned char *s=t->network->segments+(size_t)t->current.route.segment*t->network->segment_stride;
    t->input.current_segment_flags=(uint16_t)((unsigned)s[10]<<8|s[11]);return true;
}
static bool construct_clone(void *context,const MwOriginalRaceAISeekConfig *config,bool *valid){
    SeekTrial *t=context;
    if(t->constructed||!mw_original_road_construct(&t->clone,&t->cookies)||
       !mw_original_road_init_from(t->network,&t->clone,&t->cookies,&t->current,false))return false;
    /* Source 80022270 clones BEFORE 80022298/2A0/30C install the seek filters.
       Rebuilding the clone with lane3 beforehand changes original geometry. */
    t->clone.route.race_filter=config->race_filter;
    t->clone.route.cop_filter=config->cop_filter;
    t->clone.route.lane_type=config->lane_type;
    *valid=t->clone.route.valid;t->constructed=true;return true;
}
static bool path_type(void *context,uint32_t kind){
    SeekTrial *t=context;if(!t->constructed||kind!=0)return false;
    t->clone.route.path_type=kind;return true;
}
static bool nav_type(void *context,uint32_t kind){
    SeekTrial *t=context;if(!t->constructed||kind!=2)return false;
    t->clone.route.nav_type=kind;return true;
}
static bool advance(void *context,float distance,const float direction[3],float seconds,float position[3]){
    SeekTrial *t=context;
    if(!t->constructed||!mw_original_road_advance(t->network,&t->clone,&t->cookies,&t->world,distance,direction,seconds))return false;
    memcpy(position,t->clone.geometry.position[0],sizeof(t->clone.geometry.position[0]));return true;
}
static void destroy(void *context){((SeekTrial *)context)->constructed=false;}
size_t mw_original_ai_navigation_workspace_bytes(void){return sizeof(SeekTrial);}
size_t mw_original_ai_navigation_workspace_alignment(void){return _Alignof(SeekTrial);}
bool mw_original_ai_navigation_seek_world_work(const MwOriginalRoadNetwork *network,
    MwOriginalRoadNav *current,MwOriginalRoadRouteWorld *world,MwOriginalRaceAISeekState *state,
    const MwOriginalRaceAISeekInput *input,MwOriginalAIUpdateRoadsWorld update,void *context,bool *refreshed,void *workspace,size_t bytes){
    if(!network||!network->nodes||!network->segments||!network->profiles||!network->invalid_profile||
       network->segment_stride<22||!current||!world||!state||!input||!update||!refreshed||!workspace||
       bytes<sizeof(SeekTrial)||(uintptr_t)workspace%_Alignof(SeekTrial))return false;
    SeekTrial *t=workspace;memset(t,0,sizeof(*t));t->network=network;t->current=*current;t->world=*world;
    t->input=*input;t->update=update;t->context=context;
    MwOriginalRaceAISeekState next=*state;bool changed=false;
    MwOriginalRaceAISeekHooks hooks={update_roads,construct_clone,path_type,nav_type,advance,destroy,t};
    if(!mw_original_race_ai_seek(&next,&t->input,&hooks,&changed))return false;
    *current=t->current;*world=t->world;*state=next;*refreshed=changed;return true;
}
bool mw_original_ai_navigation_seek_world(const MwOriginalRoadNetwork *network,
    MwOriginalRoadNav *current,MwOriginalRoadRouteWorld *world,MwOriginalRaceAISeekState *state,
    const MwOriginalRaceAISeekInput *input,MwOriginalAIUpdateRoadsWorld update,void *context,bool *refreshed){
    SeekTrial workspace;
    return mw_original_ai_navigation_seek_world_work(network,current,world,state,input,update,context,refreshed,&workspace,sizeof(workspace));
}
typedef struct {MwOriginalAIUpdateRoads update;void *context;} LegacyUpdate;
static bool legacy_update(void *context,const MwOriginalRoadNetwork *n,MwOriginalRoadNav *current,MwOriginalRoadRouteWorld *world){
    (void)world;LegacyUpdate *legacy=context;return legacy->update(legacy->context,n,current);
}
bool mw_original_ai_navigation_seek(const MwOriginalRoadNetwork *network,
    MwOriginalRoadNav *current,MwOriginalRoadRouteWorld *world,MwOriginalRaceAISeekState *state,
    const MwOriginalRaceAISeekInput *input,MwOriginalAIUpdateRoads update,void *context,bool *refreshed){
    if(!update)return false;
    LegacyUpdate legacy={update,context};
    return mw_original_ai_navigation_seek_world(network,current,world,state,input,legacy_update,&legacy,refreshed);
}
