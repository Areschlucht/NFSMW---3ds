#include "mw_world_cache.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static void word(unsigned char *p,uint32_t v){p[0]=(unsigned char)(v>>24);p[1]=(unsigned char)(v>>16);p[2]=(unsigned char)(v>>8);p[3]=(unsigned char)v;}
static void real(unsigned char *p,float v){uint32_t u;memcpy(&u,&v,4);word(p,u);}
int main(void){
    unsigned char node[64]={0},ci[64]={0},asset[16]={0};node[8]=4;
    word(node+20,0x00090003);word(node+24,0x00070005);word(node+28,0x00020009);word(node+32,0x00090003);
    real(ci,1);real(ci+20,1);real(ci+40,1);real(ci+60,10);
    MwWorldCacheEntry entries[4]={
        {.instance=ci,.collision_id=7,.instance_index=5},
        {.instance=ci,.asset=asset,.collision_id=7,.instance_index=5},
        {.instance=ci,.asset=asset,.collision_id=2,.instance_index=9,.runtime_flags=0x40},
        {.instance=ci,.asset=asset,.collision_id=9,.instance_index=3}};
    uint32_t offset=0;MwWorldGrid grid={.data=node,.bytes=sizeof(node),.node_offsets=&offset,.rows=1,.columns=1,.inverse_cell_size=1};
    MwWorldCacheLookupSlot slots[4],saved_slots[4];memset(slots,0x5c,sizeof(slots));memcpy(saved_slots,slots,sizeof(slots));
    MwWorldCacheLookup lookup={0},saved_lookup=lookup;
    assert(mw_world_cache_lookup_build(entries,4,slots,3,&lookup)==WORLD_COLLISION_BUDGET);
    assert(!memcmp(slots,saved_slots,sizeof(slots))&&!memcmp(&lookup,&saved_lookup,sizeof(lookup)));
    assert(!mw_world_cache_lookup_build(entries,4,slots,4,&lookup));
    assert(slots[1].source_id==0x00070005&&slots[1].candidate_index==0&&slots[2].candidate_index==1);
    const float center[3]={0};MwWorldCacheEntry linear[4],indexed[4];MwWorldCacheList a,b;
    assert(!mw_world_grid_instances(&grid,entries,4,center,.5f,0,linear,4,&a));
    assert(!mw_world_grid_instances_indexed(&grid,&lookup,center,.5f,0,indexed,4,&b));
    assert(a.count==2&&b.count==2&&indexed[0].collision_id==9&&indexed[1].collision_id==2);
    assert(!memcmp(linear,indexed,a.count*sizeof(*linear)));
    assert(!mw_world_grid_instances_indexed(&grid,&lookup,center,.5f,0x40,indexed,4,&b)&&b.count==1&&indexed[0].collision_id==9);
    memset(indexed,0xa5,sizeof(indexed));memcpy(linear,indexed,sizeof(indexed));
    assert(mw_world_grid_instances_indexed(&grid,&lookup,center,.5f,0,indexed,1,&b)==WORLD_COLLISION_BUDGET);
    assert(b.count==2&&!b.original_order&&!memcmp(linear,indexed,sizeof(indexed)));
    assert(!mw_world_cache_lookup_build(entries,0,NULL,0,&lookup));
    assert(!mw_world_grid_instances_indexed(&grid,&lookup,center,.5f,0,NULL,0,&b)&&b.count==0&&b.original_order);
    puts("indexed source cache: first duplicate, traversal order, mask, de-duplication, atomic budget, empty activation PASS");
    return 0;
}
