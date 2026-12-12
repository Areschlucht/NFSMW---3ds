#include "mw_original_ambient_shadow.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
typedef struct {MwOriginalShadowTerrain terrain;unsigned calls,fail_at;} Failure;
static bool failing(void *context,MwWheelWorldPosition *state,const float point[3],bool cache,float *height)
{
    Failure *f=context;f->calls++;
    bool ok=mw_original_ambient_shadow_collider_ground(&f->terrain,state,point,cache,height);
    return ok&&f->calls!=f->fail_at;
}
int main(void)
{
    MwWheelWorldTriangle faces[2]={
        {.point0={-100,0,-100},.point1={-100,0,100},.point2={100,0,-100},.surface_key=1,.attributes=4},
        {.point0={100,0,-100},.point1={-100,0,100},.point2={100,0,100},.surface_key=1,.attributes=4}};
    MwOriginalShadowTerrain terrain={faces,2};
    MwOriginalSunProfile sun={.shadow_position={5300,-3550,3000}};
    MwOriginalAmbientShadowInput in={.position_source={0,0,1},.bounds_min={-2,-1,-.5f},.bounds_max={2,1,.75f},
        .sun=&sun,.game_flow=6,.type4_scale=.4300000071525574f,.collider_present=true,.texture_present=true};
    memcpy(in.model_source,identity,sizeof(identity));memcpy(in.light_matrix_source,identity,sizeof(identity));
    in.model_source[14]=1;in.light_matrix_source[14]=1;
    float car_scale[16],render[16];memcpy(render,identity,sizeof(render));render[14]=-4;
    assert(mw_original_ambient_shadow_default_scale(car_scale)&&!memcmp(car_scale,identity,sizeof(identity)));
    assert(mw_original_ambient_shadow_bind_matrices(&in,render,car_scale));
    assert(in.model_source[14]==1&&in.light_matrix_source[14]==-1);
    MwOriginalAmbientShadowInput saved_input=in;float singular[16]={0};
    assert(!mw_original_ambient_shadow_bind_matrices(&in,singular,car_scale)&&!memcmp(&in,&saved_input,sizeof(in)));
    render[3]=NAN;
    assert(!mw_original_ambient_shadow_bind_matrices(&in,render,car_scale)&&!memcmp(&in,&saved_input,sizeof(in)));
    assert(!mw_original_ambient_shadow_default_scale(NULL));
    MwOriginalAmbientShadowState state={.world={.y_offset=.025f},.plane_source={0,0,1}};
    MwOriginalAmbientShadowGeometry geometry;
    assert(mw_original_ambient_shadow_produce(&state,&in,mw_original_ambient_shadow_collider_ground,&terrain,&geometry));
    assert(geometry.queries==18&&geometry.strip_mask==7&&geometry.rgba==0x15808080u);
    assert(state.cached_height==0&&state.altitude==1&&state.world.y_offset==1.25f&&(state.world.flags&0x80000000u));
    assert((uint16_t)state.world.flags==18);
    for(unsigned i=0;i<16;i++)assert(geometry.positions_source[i][2]==0);
    MwOriginalAmbientShadowState old_state=state;
    MwOriginalAmbientShadowGeometry old_geometry=geometry;
    Failure failure={terrain,0,9};
    assert(!mw_original_ambient_shadow_produce(&state,&in,failing,&failure,&geometry)&&failure.calls==9);
    assert(!memcmp(&state,&old_state,sizeof(state))&&!memcmp(&geometry,&old_geometry,sizeof(geometry)));
    assert(!mw_original_ambient_shadow_produce(&state,&in,NULL,NULL,&geometry));
    assert(!memcmp(&state,&old_state,sizeof(state))&&!memcmp(&geometry,&old_geometry,sizeof(geometry)));
    in.bounds_min[0]=NAN;
    assert(!mw_original_ambient_shadow_produce(&state,&in,mw_original_ambient_shadow_collider_ground,&terrain,&geometry));
    assert(!memcmp(&state,&old_state,sizeof(state))&&!memcmp(&geometry,&old_geometry,sizeof(geometry)));
    in.bounds_min[0]=-2;in.game_flow=3;
    assert(mw_original_ambient_shadow_produce(&state,&in,NULL,NULL,&geometry));
    assert(!geometry.queries&&geometry.strip_mask==7&&geometry.rgba==0x6e808080u);
    for(unsigned i=0;i<16;i++)assert(geometry.positions_source[i][2]==0);
    in.game_flow=6;in.source_car_type=4;terrain.count=0;state.cached_height=7;state.altitude=0;
    assert(mw_original_ambient_shadow_produce(&state,&in,mw_original_ambient_shadow_collider_ground,&terrain,&geometry));
    assert(geometry.queries==18&&!geometry.strip_mask&&state.cached_height==7&&state.altitude==0);
    for(unsigned i=0;i<4;i++)assert(geometry.row_rejected[i]==4);
    for(unsigned i=0;i<16;i++)assert(geometry.positions_source[i][2]==-100);
    in.source_car_type=0;
    assert(mw_original_ambient_shadow_produce(&state,&in,mw_original_ambient_shadow_collider_ground,&terrain,&geometry));
    for(unsigned i=0;i<16;i++)assert(geometry.positions_source[i][2]==7);
    assert(geometry.strip_mask==7);
    in.texture_present=false;
    assert(mw_original_ambient_shadow_produce(&state,&in,mw_original_ambient_shadow_collider_ground,&terrain,&geometry));
    assert(!geometry.strip_mask);
    float p[3]={NAN,0,0},height=99;MwWheelWorldPosition original=state.world;
    assert(!mw_original_ambient_shadow_collider_ground(&terrain,&state.world,p,true,&height));
    assert(height==99&&!memcmp(&state.world,&original,sizeof(original)));
    puts("original ambient shadow state, terrain and rollback PASS");return 0;
}
