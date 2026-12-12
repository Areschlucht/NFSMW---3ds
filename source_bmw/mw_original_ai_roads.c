#include "mw_original_ai_roads.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static float f32(float value){volatile float v=value;return v;}
static bool finite3(const float v[3]){return isfinite(v[0])&&isfinite(v[1])&&isfinite(v[2]);}
static unsigned be16(const unsigned char *p){return (unsigned)p[0]<<8|p[1];}
static float befloat(const unsigned char *p){uint32_t bits=(uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];float v;memcpy(&v,&bits,4);return v;}
static float dot(const float a[3],const float b[3]){return fmaf(a[2],b[2],f32(f32(a[0]*b[0])+f32(a[1]*b[1])));}
static float length(const float v[3]){return mw_gekko_sqrt_newton1(dot(v,v));}
static void subtract(const float a[3],const float b[3],float out[3]){for(unsigned i=0;i<3;i++)out[i]=f32(a[i]-b[i]);}
static void unit(const float v[3],float out[3]){float n=length(v),inverse=n==0?0:f32(1/n);for(unsigned i=0;i<3;i++)out[i]=f32(v[i]*inverse);}
static bool context(const MwOriginalRoadNetwork *n,const MwOriginalRoadNav *nav,MwOriginalRoadBoundContext *out){
    if(!n||!n->segments||!n->nodes||!n->profiles||n->segment_stride<22||nav->route.segment>=n->segment_count||nav->route.node_index>1)return false;
    const unsigned char *s=n->segments+(size_t)nav->route.segment*n->segment_stride;
    *out=(MwOriginalRoadBoundContext){.segment=s,.nav_type=nav->route.nav_type,.lane_type=nav->route.lane_type,
        .node_index=nav->route.node_index,.vehicle_half_width=nav->route.vehicle_half_width};
    for(unsigned i=0;i<2;i++){
        unsigned id=be16(s+i*2);if(id>=n->node_count)return false;
        const unsigned char *p=n->nodes+(size_t)id*32;
        for(unsigned j=0;j<3;j++)out->node_position[i][j]=befloat(p+j*4);
        int profile=(int16_t)be16(p+14);
        out->profile[i]=profile<0?n->invalid_profile:(unsigned)profile<n->profile_count?n->profiles+(size_t)profile*64:NULL;
        if(!out->profile[i]||!finite3(out->node_position[i]))return false;
    }
    return true;
}
typedef struct {MwOriginalRoadNav nav;MwOriginalRoadCookies cookies;} PathWorkspace;
static bool aligned_workspace(void *workspace,size_t bytes,size_t required,size_t alignment){return workspace&&bytes>=required&&(uintptr_t)workspace%alignment==0;}
size_t mw_original_ai_path_workspace_bytes(void){return sizeof(PathWorkspace);}
size_t mw_original_ai_path_workspace_alignment(void){return _Alignof(PathWorkspace);}
static bool path_init_in_place(const MwOriginalRoadNetwork *n,const MwOriginalAIPathSpot *spot,MwOriginalRoadNav *next,MwOriginalRoadCookies *trail){
    MwOriginalRoadNav *nav=next;MwOriginalRoadCookies *cookies=trail;
    if(!n||!spot||!nav||!cookies||spot->segment<0||!isfinite(spot->parameter)||!isfinite(spot->lane_offset))return false;
    next->route.segment=(uint16_t)spot->segment;next->route.path_type=0;next->route.nav_type=2;next->route.lane_type=3;
    next->route.node_index=1;MwOriginalRoadBoundContext c;if(!context(n,next,&c))return false;
    float chord[3],direction[3];subtract(c.node_position[1],c.node_position[0],chord);unit(chord,direction);
    float parameter=spot->parameter;
    if(!spot->direction){for(unsigned i=0;i<3;i++)direction[i]=-direction[i];parameter=f32(1-parameter);}
    float canonical[3];unit(chord,canonical);
    bool reverse=dot(direction,canonical)<0;
    if(next->route.race_filter)reverse=!(be16(c.segment+10)&4u);
    next->route.node_index=(uint8_t)!reverse;next->geometry.parameter=reverse?fabsf(f32(1-parameter)):parameter;
    next->route.valid=true;next->dead_end=false;next->geometry.lane_offset=next->geometry.from_lane_offset=next->geometry.to_lane_offset=0;next->route.lane_offset=0;
    if(!context(n,next,&c)||!mw_original_road_set_bound(&next->geometry,&c,0,false)||!mw_original_road_set_bound(&next->geometry,&c,0,true)||
       !mw_original_road_set_control(&next->geometry,&c,true)||!mw_original_road_set_control(&next->geometry,&c,false)||
       !mw_original_road_rebuild(&next->geometry,(uint16_t)be16(c.segment+10))||!mw_original_road_evaluate(&next->geometry,(uint16_t)be16(c.segment+10)))return false;
    trail->navigation_index=0;if(trail->present){trail->count=0;trail->cursor=-1;}
    return mw_original_road_cookie_update(next,trail,3)&&mw_original_road_change_lanes(n,next,spot->lane_offset,0);
}
bool mw_original_ai_path_spot_init_work(const MwOriginalRoadNetwork *n,const MwOriginalAIPathSpot *spot,MwOriginalRoadNav *nav,MwOriginalRoadCookies *cookies,void *workspace,size_t bytes){
    if(!nav||!cookies||!aligned_workspace(workspace,bytes,sizeof(PathWorkspace),_Alignof(PathWorkspace)))return false;
    PathWorkspace *w=workspace;w->nav=*nav;w->cookies=*cookies;
    if(!path_init_in_place(n,spot,&w->nav,&w->cookies))return false;
    *nav=w->nav;*cookies=w->cookies;return true;
}
bool mw_original_ai_path_spot_init(const MwOriginalRoadNetwork *n,const MwOriginalAIPathSpot *spot,MwOriginalRoadNav *nav,MwOriginalRoadCookies *cookies){
    PathWorkspace workspace;return mw_original_ai_path_spot_init_work(n,spot,nav,cookies,&workspace,sizeof(workspace));
}
bool mw_original_ai_path_spot_target_work(const MwOriginalRoadNetwork *n,const MwOriginalAIPathSpot *spot,const float target[3],MwOriginalRoadNav *nav,MwOriginalRoadCookies *cookies,void *workspace,size_t bytes){
    if(!spot||!target||!nav||!cookies||!finite3(target)||!aligned_workspace(workspace,bytes,sizeof(PathWorkspace),_Alignof(PathWorkspace)))return false;
    PathWorkspace *w=workspace;w->nav=*nav;w->cookies=*cookies;w->cookies.present=false;
    MwOriginalAIPathSpot centre=*spot;centre.lane_offset=0;
    if(!path_init_in_place(n,&centre,&w->nav,&w->cookies))return false;
    MwOriginalRoadNav *next=&w->nav;
    float forward[3],delta[3];unit(next->geometry.forward,forward);subtract(target,next->geometry.position[0],delta);
    float offset=fmaf(delta[0],forward[2],-f32(forward[0]*delta[2]));
    MwOriginalRoadBoundContext c;if(!context(n,next,&c))return false;
    if(!mw_original_road_set_bound(&next->geometry,&c,offset,false)||!mw_original_road_set_bound(&next->geometry,&c,offset,true))return false;
    next->geometry.lane_offset=next->geometry.from_lane_offset=next->geometry.to_lane_offset=offset;next->route.lane_offset=offset;
    if(!mw_original_road_set_control(&next->geometry,&c,true)||!mw_original_road_set_control(&next->geometry,&c,false)||
       !mw_original_road_rebuild(&next->geometry,(uint16_t)be16(c.segment+10))||!mw_original_road_evaluate(&next->geometry,(uint16_t)be16(c.segment+10)))return false;
    w->cookies=*cookies;MwOriginalRoadCookies *trail=&w->cookies;trail->navigation_index=0;if(trail->present){trail->count=0;trail->cursor=-1;}
    float snapped;
    if(!mw_original_road_cookie_update(next,trail,3)||!mw_original_road_snap_lane(&c,offset,&snapped)||!mw_original_road_change_lanes(n,next,snapped,0))return false;
    *nav=*next;*cookies=*trail;return true;
}
bool mw_original_ai_path_spot_target(const MwOriginalRoadNetwork *n,const MwOriginalAIPathSpot *spot,const float target[3],MwOriginalRoadNav *nav,MwOriginalRoadCookies *cookies){
    PathWorkspace workspace;return mw_original_ai_path_spot_target_work(n,spot,target,nav,cookies,&workspace,sizeof(workspace));
}
static bool change_and_advance(const MwOriginalRoadNetwork *n,MwOriginalRoadNav *nav,MwOriginalRoadCookies *cookies,
    MwOriginalRoadRouteWorld *world,float offset,float distance,const float direction[3]){
    MwOriginalRoadBoundContext c;if(!context(n,nav,&c))return false;
    float snapped;
    return mw_original_road_snap_lane(&c,offset,&snapped)&&mw_original_road_change_lanes(n,nav,snapped,0)&&
        mw_original_road_advance(n,nav,cookies,world,distance,direction,0);
}
static bool roads_update_in_place(const MwOriginalRoadNetwork *n,MwOriginalAIRoadsState *next,MwOriginalRoadRouteWorld *w,
    const MwOriginalAIRoadsInput *input,MwOriginalAIRoadWalker walker,void *user,PathWorkspace *scratch){
    MwOriginalAIRoadsState *state=next;MwOriginalRoadRouteWorld *world=w;
    if(!n||!state||!world||!input||!walker||!isfinite(input->source_clock)||!finite3(input->position)||
       !finite3(input->world_velocity)||!finite3(input->forward)||!isfinite(state->last_full_update)||!isfinite(state->last_update))return false;
    float delta[3];subtract(input->position,next->current.geometry.position[0],delta);
    bool near=length(delta)<20&&next->current.route.valid&&next->future.route.valid;
    if(near&&f32(input->source_clock-next->last_update)<.019999999552965164f)return true;
    float velocity[3];memcpy(velocity,input->world_velocity,12);float speed=length(velocity);
    next->current.route.race_filter=next->future.route.race_filter=input->perpetrator_is_racing&&input->source_racer_filter_enabled;
    if(near&&f32(input->source_clock-next->last_full_update)<.33000001311302185f){
        next->last_update=input->source_clock;
        float forward[3],side[3],normal_side[3];unit(next->current.geometry.forward,forward);
        side[0]=forward[2];side[1]=0;side[2]=-forward[0];unit(side,normal_side);
        float lateral=dot(normal_side,delta),distance=dot(forward,delta);
        if(distance>.05000000074505806f){
            float offset=f32(next->current.geometry.lane_offset+lateral);
            if(!change_and_advance(n,&next->current,&next->current_cookies,w,offset,distance,next->current.geometry.forward))return false;
        }
        float separation[3];subtract(next->future.geometry.position[0],next->current.geometry.position[0],separation);
        distance=f32(speed-length(separation));
        if(distance>.05000000074505806f){
            float target[3],direction[3];subtract(next->far_position,next->future.geometry.position[0],target);unit(target,direction);
            unit(next->future.geometry.forward,forward);side[0]=forward[2];side[1]=0;side[2]=-forward[0];
            float offset=f32(next->future.geometry.lane_offset+f32(f32(dot(velocity,side)*distance)/speed));
            float amount=f32(distance*dot(direction,forward));
            if(!change_and_advance(n,&next->future,&next->future_cookies,w,offset,amount,direction))return false;
        }
    }else{
        next->last_full_update=input->source_clock;
        if(speed<1){memcpy(velocity,input->forward,12);speed=length(velocity);}
        if(speed==0||!isfinite(speed))return false;
        float direction[3],inverse=f32(1/speed);for(unsigned i=0;i<3;i++)direction[i]=f32(velocity[i]*inverse);
        float a=f32(2/speed);if(a<1)a=1;a=f32(speed*a);
        float b=f32(90/speed);if(b<2)b=2;b=f32(speed*b);
        MwOriginalAIPathSpot spots[3];bool found=false;
        if(!walker(user,input->position,direction,a,b,next->previous_segment,next->previous_node,input->perpetrator_is_racing,spots,&found))return false;
        if(found){
            next->current.route.traffic_filter=next->current.route.cop_filter=false;
            next->future.route.traffic_filter=next->future.route.cop_filter=false;
            if(!mw_original_ai_path_spot_init_work(n,&spots[0],&next->current,&next->current_cookies,scratch,sizeof(*scratch))||
               !mw_original_ai_path_spot_init_work(n,&spots[1],&next->future,&next->future_cookies,scratch,sizeof(*scratch)))return false;
            next->previous_segment=(int16_t)next->future.route.segment;next->previous_node=next->future.route.node_index;
            if(!mw_original_road_construct(&scratch->nav,&scratch->cookies)||!path_init_in_place(n,&spots[2],&scratch->nav,&scratch->cookies))return false;
            memcpy(next->far_position,scratch->nav.geometry.position[0],12);unit(scratch->nav.geometry.forward,next->far_direction);
        }
    }
    return true;
}
typedef struct {MwOriginalAIRoadsState roads;MwOriginalRoadRouteWorld world;PathWorkspace path;} RoadsWorkspace;
size_t mw_original_ai_roads_workspace_bytes(void){return sizeof(RoadsWorkspace);}
size_t mw_original_ai_roads_workspace_alignment(void){return _Alignof(RoadsWorkspace);}
bool mw_original_ai_roads_update_work(const MwOriginalRoadNetwork *n,MwOriginalAIRoadsState *state,MwOriginalRoadRouteWorld *world,
    const MwOriginalAIRoadsInput *input,MwOriginalAIRoadWalker walker,void *user,void *workspace,size_t bytes){
    if(!state||!world||!aligned_workspace(workspace,bytes,sizeof(RoadsWorkspace),_Alignof(RoadsWorkspace)))return false;
    RoadsWorkspace *w=workspace;w->roads=*state;w->world=*world;
    if(!roads_update_in_place(n,&w->roads,&w->world,input,walker,user,&w->path))return false;
    *state=w->roads;*world=w->world;return true;
}
bool mw_original_ai_roads_update(const MwOriginalRoadNetwork *n,MwOriginalAIRoadsState *state,MwOriginalRoadRouteWorld *world,
    const MwOriginalAIRoadsInput *input,MwOriginalAIRoadWalker walker,void *user){
    RoadsWorkspace workspace;return mw_original_ai_roads_update_work(n,state,world,input,walker,user,&workspace,sizeof(workspace));
}
typedef struct {MwOriginalAIRoadsState roads;PathWorkspace path;const MwOriginalAIRoadsInput *input;MwOriginalAIRoadWalker walker;void *context;} RoadsSeekTrial;
static bool seek_update(void *context,const MwOriginalRoadNetwork *n,MwOriginalRoadNav *current,MwOriginalRoadRouteWorld *world){
    RoadsSeekTrial *trial=context;trial->roads.current=*current;
    if(!roads_update_in_place(n,&trial->roads,world,trial->input,trial->walker,trial->context,&trial->path))return false;
    *current=trial->roads.current;return true;
}
size_t mw_original_ai_roads_seek_workspace_alignment(void){return _Alignof(RoadsSeekTrial);}
size_t mw_original_ai_roads_seek_workspace_bytes(void){return sizeof(RoadsSeekTrial)+mw_original_ai_navigation_workspace_alignment()-1+mw_original_ai_navigation_workspace_bytes();}
bool mw_original_ai_roads_seek_work(const MwOriginalRoadNetwork *n,MwOriginalAIRoadsState *roads,
    MwOriginalRoadRouteWorld *world,MwOriginalRaceAISeekState *seek,const MwOriginalAIRoadsInput *input,
    const MwOriginalRaceAISeekInput *seek_input,MwOriginalAIRoadWalker walker,void *context,bool *refreshed,void *workspace,size_t bytes){
    if(!roads||!world||!seek||!input||!seek_input||!walker||!refreshed||!aligned_workspace(workspace,bytes,mw_original_ai_roads_seek_workspace_bytes(),_Alignof(RoadsSeekTrial)))return false;
    RoadsSeekTrial *trial=workspace;trial->roads=*roads;trial->input=input;trial->walker=walker;trial->context=context;
    size_t alignment=mw_original_ai_navigation_workspace_alignment();uintptr_t tail=(uintptr_t)(trial+1);tail+=(alignment-tail%alignment)%alignment;
    MwOriginalRoadRouteWorld w=*world;MwOriginalRaceAISeekState cache=*seek;
    MwOriginalRaceAISeekInput observation=*seek_input;observation.source_clock=input->source_clock;
    memcpy(observation.world_velocity,input->world_velocity,12);
    observation.perpetrator_is_racing=input->perpetrator_is_racing;observation.source_racer_filter_enabled=input->source_racer_filter_enabled;
    bool changed=false;
    if(!mw_original_ai_navigation_seek_world_work(n,&trial->roads.current,&w,&cache,&observation,seek_update,trial,&changed,(void *)tail,bytes-(tail-(uintptr_t)workspace)))return false;
    *roads=trial->roads;*world=w;*seek=cache;*refreshed=changed;return true;
}
bool mw_original_ai_roads_seek(const MwOriginalRoadNetwork *n,MwOriginalAIRoadsState *roads,
    MwOriginalRoadRouteWorld *world,MwOriginalRaceAISeekState *seek,const MwOriginalAIRoadsInput *input,
    const MwOriginalRaceAISeekInput *seek_input,MwOriginalAIRoadWalker walker,void *context,bool *refreshed){
    size_t bytes=mw_original_ai_roads_seek_workspace_bytes();max_align_t workspace[(bytes+sizeof(max_align_t)-1)/sizeof(max_align_t)];
    return mw_original_ai_roads_seek_work(n,roads,world,seek,input,seek_input,walker,context,refreshed,workspace,sizeof(workspace));
}
