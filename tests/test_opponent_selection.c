#include "mw_opponent_selection.h"
#include "mw_opening_actors.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static MwOpeningActors actors,before;
static unsigned char *load(const char *path,size_t *size){FILE*f=fopen(path,"rb");assert(f&&!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0);rewind(f);unsigned char*p=malloc((size_t)n);assert(p&&fread(p,1,(size_t)n,f)==(size_t)n&&!fclose(f));*size=(size_t)n;return p;}
static int drive(void*c,DriveState*s,float*h,DriveInput in,float dt){(void)c;(void)h;return drive_step(s,in,dt)?1:-1;}
static int reject_drive(void*c,DriveState*s,float*h,DriveInput in,float dt){(void)c;(void)in;(void)dt;s->x=99;*h=100;return -1;}
static void put(unsigned char*p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static uint32_t crc(const unsigned char*p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
int main(int argc,char **argv){
 assert(argc==6);size_t n[5];unsigned char *data[5];for(unsigned i=0;i<5;i++)data[i]=load(argv[i+1],n+i);
 MwOpponentPool pool;MwRaceAIPack pack;MwEventCatalog catalog;MwTrafficWorld roads;MwPursuitPack police;
 assert(mw_opponent_pool_open(&pool,data[0],n[0])&&pool.count==44);
 unsigned char *bad=malloc(n[0]);assert(bad);MwOpponentPool retained=pool;
 const unsigned offsets[]={16,20,24,28,32,96,128+12,128+16,128+40};
 const uint32_t corrupt[]={0,0,0,1,0,1,2,0x7fc00000,1};
 for(unsigned i=0;i<sizeof offsets/sizeof *offsets;i++){
  memcpy(bad,data[0],n[0]);put(bad+offsets[i],corrupt[i]);put(bad+12,crc(bad+16,n[0]-16));
  assert(!mw_opponent_pool_open(&pool,bad,n[0])&&!memcmp(&pool,&retained,sizeof pool));
 }
 memcpy(bad,data[0],n[0]);memcpy(bad+176,bad+128,4);put(bad+12,crc(bad+16,n[0]-16));
 assert(!mw_opponent_pool_open(&pool,bad,n[0])&&!memcmp(&pool,&retained,sizeof pool));free(bad);
 assert(mw_race_ai_pack_open(&pack,data[1],n[1]));assert(mw_event_catalog_open(&catalog,data[2],n[2]));assert(mw_traffic_open(&roads,data[3],n[3]));assert(mw_pursuit_pack_open(&police,data[4],n[4]));
 unsigned eligible=0;for(unsigned i=0;i<pool.count;i++){MwOpponentCandidate c;assert(mw_opponent_pool_get(&pool,i,&c));eligible+=c.random_opponent;}assert(eligible==34);
 const uint32_t starters[]={0x79054b53,0x5a784095,0xa6ee7a11,0x5bff2fb0};
 const uint32_t events[]={0x8005864a,0x96b4a884,0xfb37e4ed};
 const uint32_t actor_keys[]={0x653c0870,0x20a03163,0x0cbded38};
 for(unsigned car=0;car<4;car++)for(unsigned e=0;e<3;e++){
  uint32_t seed=mw_opponent_seed_from_ticker(123+car*17+e),first_seed=seed;
  assert(mw_race_ai_has_event(&pack,events[e])&&mw_race_ai_event_needs_selection(&pack,events[e]));
  assert(mw_race_ai_bind_selection(&pack,NULL));MwRaceAISpec unavailable;
  assert(!mw_race_ai_spec(&pack,events[e],0,&unavailable));before=actors;
  assert(!mw_opening_actors_begin(&actors,&pack,&police,&catalog,&roads,events[e],(float[3]){0,0,0},1,(float[3]){0,0,0}));
  assert(!memcmp(&actors,&before,sizeof actors));
  MwRaceAISelection selection,repeat;assert(mw_opponent_select_stock_race(&pool,&pack,events[e],starters[car],&seed,&selection));
  assert(selection.count==3&&seed!=first_seed);uint32_t repeated_seed=first_seed;
  assert(mw_opponent_select_stock_race(&pool,&pack,events[e],starters[car],&repeated_seed,&repeat));
  assert(seed==repeated_seed&&!memcmp(&selection,&repeat,sizeof selection));
  for(unsigned i=0;i<3;i++){
   MwOpponentCandidate c;assert(selection.actors[i].key==actor_keys[i]);
   assert(!selection.actors[i].explicit_spawn&&selection.actors[i].random_assignment&&!*selection.actors[i].preset);
   assert(mw_opponent_pool_find(&pool,selection.actors[i].physical_key,&c)&&c.random_opponent);
   assert(c.model_key==selection.actors[i].model_key&&!strcmp(c.model,selection.actors[i].model));
  }
  assert(selection.actors[0].physical_key==selection.actors[2].physical_key);
  assert(selection.actors[0].physical_key!=selection.actors[1].physical_key);
  assert(mw_race_ai_bind_selection(&pack,&selection));
  MwRaceAISelection forged=selection;forged.actors[0].key^=1;assert(!mw_race_ai_bind_selection(&pack,&forged)&&pack.selection==&selection);
  assert(mw_opening_actors_begin(&actors,&pack,&police,&catalog,&roads,events[e],(float[3]){0,0,0},1,(float[3]){0,0,0}));
  assert(actors.race.count==3&&!mw_opening_actors_start(&actors));
  for(unsigned i=0;i<3;i++){assert(actors.race.actors[i].path_count>2);assert(mw_opening_actors_admit_racer(&actors,i,true));}
  assert(mw_opening_actors_start(&actors));MwRaceProgress player;assert(mw_race_begin(&player,&actors.race.route));unsigned rank=999;
  assert(!mw_opening_actors_rank(&actors,&player,(float[3]){0,0,0},&rank));
  DriveState motion={0};MwOpeningActorsWork work;
  assert(mw_opening_actors_update(&actors,&motion,0,(float[3]){0,0,0},1,33334,drive,NULL,&work)&&work.ticks==1&&work.race.drive_calls==3);
  assert(mw_opening_actors_rank(&actors,&player,(float[3]){0,0,0},&rank)&&rank>=1&&rank<=4);
  assert(!mw_opening_actors_update(&actors,&motion,0,(float[3]){0,0,0},1,33334,reject_drive,NULL,&work));
  assert(!mw_opening_actors_rank(&actors,&player,(float[3]){0,0,0},&rank));
  printf("starter%08x event%08x: %s/%s/%s admitted on actual road guides\n",starters[car],events[e],selection.actors[0].model,selection.actors[1].model,selection.actors[2].model);
  mw_opening_actors_reset(&actors);
 }
 unsigned admitted_events=0;
 for(unsigned row=0;row<pack.event_count;row++){
  const unsigned char *p=pack.data+pack.events_at+row*16;
  uint32_t key=(uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
  uint32_t seed=123+row;MwRaceAISelection selection;
  assert(mw_race_ai_bind_selection(&pack,NULL));
  if(mw_race_ai_event_needs_selection(&pack,key)){
   assert(mw_opponent_select_stock_race(&pool,&pack,key,starters[0],&seed,&selection));
   assert(mw_race_ai_bind_selection(&pack,&selection));
  }
  assert(mw_opening_actors_begin(&actors,&pack,&police,&catalog,&roads,key,(float[3]){0},1,(float[3]){0}));
  for(unsigned i=0;i<actors.race.count;i++){
   assert(actors.race.actors[i].path_count>2);
   assert(mw_opening_actors_admit_racer(&actors,i,true));
  }
  assert(mw_opening_actors_admit_police(&actors,true));
  assert(mw_opening_actors_start(&actors));admitted_events++;
 }
 printf("All %u exported source rosters selected, planned and admitted on actual road network\n",admitted_events);
 uint32_t seed=123,original=seed;unsigned count=999;MwOpponentCandidate result[2];memset(result,0x5a,sizeof result);MwOpponentCandidate saved[2];memcpy(saved,result,sizeof saved);
 assert(!mw_opponent_select(&pool,(float[3]){-1,-1,-1},&seed,result,&count)&&seed==original&&count==999&&!memcmp(result,saved,sizeof saved));
 assert(!mw_opponent_select_stock_race(&pool,&pack,events[0],0xdeadbeef,&seed,(MwRaceAISelection[1]){{0}})&&seed==original);
 assert(mw_race_ai_bind_selection(&pack,NULL));for(unsigned i=0;i<5;i++)free(data[i]);
 puts("Original source selector: four starter profiles x three events, source actor order, seed determinism, actual route/admission/rank and failure gates PASS");return 0;
}
