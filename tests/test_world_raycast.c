#include "mw_world_raycast.h"
#include <assert.h>
#include <math.h>
#include <string.h>
static void u32(unsigned char *p,uint32_t x){p[0]=x>>24;p[1]=x>>16;p[2]=x>>8;p[3]=x;}
static void fl(unsigned char *p,float x){uint32_t u;memcpy(&u,&x,4);u32(p,u);}
static void s16(unsigned char *p,int x){p[0]=(unsigned)x>>8;p[1]=x;}
int main(void){
 unsigned char ci[64]={0},asset[52]={0};fl(ci,1);fl(ci+40,1);
 asset[5]=1;asset[7]=32;asset[9]=1;asset[11]=4;
 fl(asset+16,5);fl(asset+20,-2);fl(asset+24,-5);
 fl(asset+32,5);fl(asset+36,2);fl(asset+40,5);fl(asset+44,.1f);u32(asset+48,0x12345678);
 MwWorldCacheEntry e[2]={{.instance=ci,.asset=asset,.asset_bytes=sizeof(asset),.section_id=7}};
 MwWorldCacheList list={e,1,true};float from[4]={0,0,0,1},to[4]={10,0,0,1};MwWorldRayQuery q;
 assert(mw_world_raycast_prepare(from,to,&q)==1);
 MwWorldRayHit hit={0};
 assert(mw_world_raycast_list(&list,&q,0,3,&hit)==1);
 assert(hit.kind==2&&hit.section_id==7&&hit.surface_key==0x12345678);
 assert(hit.point[0]==5&&hit.point[1]==0&&hit.point[2]==0&&hit.normal[0]==-1);
 assert(mw_world_raycast_list(&list,&q,0,1,&hit)==0);
 MwWorldRayHit saved=hit;to[1]=from[1]=2;
 assert(mw_world_raycast_prepare(from,to,&q)==1);
 assert(mw_world_raycast_list(&list,&q,0,2,&hit)==0&&!memcmp(&hit,&saved,sizeof(hit)));
 from[1]=to[1]=0;assert(mw_world_raycast_prepare(from,to,&q)==1);
 e[0].runtime_flags=4;assert(mw_world_raycast_list(&list,&q,4,3,&hit)==0);e[0].runtime_flags=0;
 /* Failure after a valid nearer hit cannot publish a partial result. */
 e[1]=e[0];e[1].asset_bytes=15;list.count=2;
 assert(mw_world_raycast_list(&list,&q,0,3,&hit)<0&&!memcmp(&hit,&saved,sizeof(hit)));
 e[1]=e[0];e[1].runtime_flags=1;
 assert(mw_world_raycast_list(&list,&q,0,3,&hit)==-4);
 list.count=1;list.original_order=false;assert(mw_world_raycast_list(&list,&q,0,3,&hit)<0);
 /* Triangle before the wall wins; a triangle behind it does not. */
 unsigned char road[60]={0};road[1]=1;road[3]=40;road[9]=1;road[11]=4;
 fl(road+20,1);s16(road+28,1600);s16(road+30,16);
 s16(road+32,-1280);s16(road+36,-1280);s16(road+38,3);
 s16(road+40,1280);s16(road+44,-1280);s16(road+52,1280);
 u32(road+56,0x87654321);
 list.original_order=true;list.count=2;e[1]=e[0];e[1].asset=road;e[1].asset_bytes=sizeof(road);
 from[1]=10;to[1]=-10;assert(mw_world_raycast_prepare(from,to,&q)==1);
 assert(mw_world_raycast_list(&list,&q,0,3,&hit)==1&&hit.kind==1&&hit.surface_key==0x87654321);
 assert(fabsf(hit.point[0]-4.5f)<.001f&&fabsf(hit.point[1]-1)<.001f);
 road[55]=1;
 assert(mw_world_raycast_list(&list,&q,1,3,&hit)==1&&hit.kind==1);
 fl(road+20,-1);
 assert(mw_world_raycast_list(&list,&q,0,3,&hit)==1&&hit.kind==2&&hit.point[0]==5);
 assert(mw_world_raycast_prepare(from,from,&q)==0);
 return 0;
}
