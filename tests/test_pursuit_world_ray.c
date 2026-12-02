#include "mw_pursuit_world_ray.h"
#include <assert.h>
#include <math.h>
#include <string.h>
static void u32(unsigned char *p,uint32_t x){p[0]=x>>24;p[1]=x>>16;p[2]=x>>8;p[3]=x;}
static void fl(unsigned char *p,float x){uint32_t u;memcpy(&u,&x,4);u32(p,u);}
int main(void){
    unsigned char grid_raw[64]={0},ci[64]={0},asset[52]={0};uint32_t offsets[16];
    for(unsigned i=0;i<16;i++)offsets[i]=UINT32_MAX;
    offsets[0]=0;grid_raw[8]=2;u32(grid_raw+20,0x70001);u32(grid_raw+24,0x70002);
    MwWorldGrid grid={grid_raw,sizeof(grid_raw),offsets,4,4,0,0,1.f/64};
    fl(ci,1);fl(ci+40,1);fl(ci+20,10);fl(ci+48,-10);fl(ci+56,-10);fl(ci+60,5);
    asset[5]=1;asset[7]=32;asset[9]=1;asset[11]=4;
    fl(asset+20,-2);fl(asset+24,-5);fl(asset+36,2);fl(asset+40,5);fl(asset+44,.1f);u32(asset+48,0x12345678);
    MwWorldCacheEntry entries[2]={{.instance=ci,.asset=asset,.asset_bytes=sizeof(asset),.collision_id=7,.instance_index=1}};
    entries[1]=entries[0];entries[1].instance_index=2;
    MwWorldCacheLookupSlot slots[2];MwWorldCacheLookup lookup;
    assert(!mw_world_cache_lookup_build(entries,2,slots,2,&lookup));
    MwWorldCacheEntry scratch[2];MwPursuitWorldRayContext context={0};
    MwPursuitWorldRay callback=mw_pursuit_world_ray_query;
    float from[4]={1,.5f,10,1},to[4]={20,.5f,10,1};bool hit=true;
    assert(!callback(&context,from,to,3,&hit)&&hit);
    assert(mw_pursuit_world_ray_bind(&context,&grid,&lookup,scratch,2,0));
    assert(callback(&context,from,to,3,&hit)&&hit);
    hit=false;assert(!callback(&context,from,to,2,&hit)&&!hit);
    MwPursuitWorldRayContext saved=context;
    assert(!mw_pursuit_world_ray_bind(&context,&grid,&lookup,entries,2,0));
    assert(!memcmp(&context,&saved,sizeof(context)));
    /* Actual sight consumer adds its own source .5m ray height; no invented
       camera or renderer positions enter the adapter. */
    MwPursuitSightObservation observation={.target_exists=true,.target_active=true,
        .actual_cop_position={1,0,10},.actual_cop_forward={1,0,0},.actual_target_position={20,0,10}};
    MwPursuitSight sight;mw_pursuit_sight_start(&sight);
    bool visible=true;
    assert(mw_pursuit_sight_can_see(&sight,&observation,callback,&context,&visible)&&!visible);
    assert(mw_pursuit_sight_step(&sight,&observation,.25f,callback,&context));
    assert(sight.time_since_seen>99);
    /* A real miss produces visible, resetting the original seen age. */
    observation.actual_cop_position[1]=observation.actual_target_position[1]=3;
    assert(mw_pursuit_sight_step(&sight,&observation,.25f,callback,&context));
    assert(sight.time_since_seen==-.25f);
    /* Budget failure does not consume sight timer/hidden latch state. */
    observation.actual_cop_position[1]=observation.actual_target_position[1]=0;
    assert(mw_pursuit_world_ray_bind(&context,&grid,&lookup,scratch,1,0));
    MwPursuitSight saved_sight=sight;
    assert(!mw_pursuit_sight_step(&sight,&observation,.25f,callback,&context));
    assert(!memcmp(&sight,&saved_sight,sizeof(sight)));
    hit=true;assert(!callback(&context,from,to,3,&hit)&&hit);
    assert(mw_pursuit_world_ray_bind(&context,&grid,&lookup,scratch,2,0));
    entries[1].asset_bytes=15;
    assert(!mw_pursuit_sight_step(&sight,&observation,.25f,callback,&context));
    assert(!memcmp(&sight,&saved_sight,sizeof(sight)));
    entries[1].asset_bytes=sizeof(asset);entries[1].runtime_flags=1;
    assert(!callback(&context,from,to,3,&hit)&&hit);
    entries[1].runtime_flags=0;
    mw_pursuit_world_ray_invalidate(&context);
    assert(!callback(&context,from,to,3,&hit)&&hit);
    assert(!mw_pursuit_sight_step(&sight,&observation,.25f,callback,&context));
    assert(!memcmp(&sight,&saved_sight,sizeof(sight)));
    return 0;
}
