#include "mw_world_segment_cache.h"
#include <assert.h>
#include <math.h>
#include <string.h>
static void be32(unsigned char*p,uint32_t x){p[0]=(unsigned char)(x>>24);p[1]=(unsigned char)(x>>16);p[2]=(unsigned char)(x>>8);p[3]=(unsigned char)x;}
static void bf(unsigned char*p,float x){uint32_t u;memcpy(&u,&x,4);be32(p,u);}
int main(void){
 unsigned char raw[64]={0},ci[3][64]={{0}},asset=0;uint32_t offsets[16];
 for(unsigned i=0;i<16;i++)offsets[i]=UINT32_MAX;
 offsets[0]=0;raw[8]=3;be32(raw+20,0x70001);be32(raw+24,0x70002);be32(raw+28,0x70001);
 MwWorldGrid grid={raw,sizeof(raw),offsets,4,4,0,0,1.f/64};
 MwWorldCacheEntry candidates[3]={{0}};
 for(unsigned i=0;i<3;i++){
  bf(ci[i],1);bf(ci[i]+40,1);bf(ci[i]+20,10);bf(ci[i]+48,-10);bf(ci[i]+56,-10);bf(ci[i]+60,5);
  candidates[i].instance=ci[i];candidates[i].asset=&asset;candidates[i].collision_id=7;candidates[i].instance_index=i==2?1:(uint16_t)(i+1);candidates[i].source_order=i;
 }
 /* Duplicate ID's first candidate is masked; the later duplicate cannot be
    substituted. Distinct ID remains admitted exactly once. */
 candidates[0].runtime_flags=0x40;MwWorldCacheLookupSlot slots[3];MwWorldCacheLookup lookup;
 assert(!mw_world_cache_lookup_build(candidates,3,slots,3,&lookup));
 MwWorldCacheEntry out[4],saved[4];memset(out,0x5a,sizeof(out));memcpy(saved,out,sizeof(out));MwWorldCacheList list={0};
 float a[4]={1,0,10,1},b[4]={30,0,10,1};
 assert(mw_world_grid_segment_instances_indexed(&grid,&lookup,a,b,0,3,out,1,&list)==WORLD_COLLISION_BUDGET);
 assert(list.count==2&&!list.original_order&&!memcmp(saved,out,sizeof(out)));
 assert(!mw_world_grid_segment_instances_indexed(&grid,&lookup,a,b,0x40,3,out,4,&list));
 assert(list.count==1&&list.original_order&&out[0].source_order==1);
 assert(!mw_world_grid_segment_instances_indexed(&grid,&lookup,a,b,0,0,out,4,&list));
 assert(list.count==2&&out[0].source_order==0&&out[1].source_order==1);
 a[1]=b[1]=10;
 assert(!mw_world_grid_segment_instances_indexed(&grid,&lookup,a,b,0,3,out,4,&list)&&!list.count);
 a[1]=b[1]=0;a[2]=b[2]=15;
 assert(!mw_world_grid_segment_instances_indexed(&grid,&lookup,a,b,0,3,out,4,&list)&&!list.count);
 a[2]=b[2]=10;a[0]=b[0]=10;
 assert(!mw_world_grid_segment_instances_indexed(&grid,&lookup,a,b,0,3,out,4,&list)&&list.count==2);
 memcpy(saved,out,sizeof(out));a[0]=NAN;
 assert(mw_world_grid_segment_instances_indexed(&grid,&lookup,a,b,0,3,out,4,&list)==WORLD_COLLISION_INVALID&&!memcmp(saved,out,sizeof(out)));
 return 0;
}
