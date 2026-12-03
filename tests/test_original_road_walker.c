#include "mw_original_road_walker.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void *load(const char *path,size_t *bytes){FILE *f=fopen(path,"rb");assert(f&&!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0);rewind(f);void *p=malloc((size_t)n);assert(p&&fread(p,1,(size_t)n,f)==(size_t)n&&!fclose(f));*bytes=(size_t)n;return p;}
int main(int argc,char **argv){
 assert(argc==3);size_t bytes;void *network_data=load(argv[1],&bytes);MwOriginalRoadNetwork network;
 assert(mw_original_road_network_open(&network,network_data,bytes));void *grid_data=load(argv[2],&bytes);MwOriginalRoadGrid grid;
 assert(mw_original_road_grid_open(&grid,grid_data,bytes));size_t work_bytes=mw_original_road_walker_workspace_bytes();
 unsigned char *seen=calloc((network.segment_count+7)/8,1);MwOriginalRoadStart *starts=calloc(network.segment_count,sizeof(*starts));void *work=malloc(work_bytes+16);
 assert(seen&&starts&&work);MwOriginalRoadWalker walker={.network=&network,.grid=&grid,.seen=seen,.seen_bytes=(network.segment_count+7)/8,
  .starts=starts,.start_capacity=network.segment_count,.workspace=work,.workspace_bytes=work_bytes};
 unsigned found_count=0;float position[3]={0},direction[3]={0,0,1};MwOriginalAIPathSpot out[3];bool found;
 for(unsigned i=0;i<32;i++){
  MwOriginalRoadNav nav;MwOriginalRoadCookies cookies;assert(mw_original_road_construct(&nav,&cookies));
  MwOriginalAIPathSpot spot={(int16_t)((i*127)%network.segment_count),i%2,.5f,0};
  assert(mw_original_ai_path_spot_init(&network,&spot,&nav,&cookies));memcpy(position,nav.geometry.position[0],12);memcpy(direction,nav.geometry.forward,12);
  assert(mw_original_road_walk(&walker,position,direction,15,100,-1,-1,i%2,out,&found));found_count+=found;
  if(found)for(unsigned j=0;j<3;j++)assert(out[j].segment>=0&&(unsigned)out[j].segment<network.segment_count&&out[j].direction<=1&&isfinite(out[j].parameter)&&isfinite(out[j].lane_offset));
 }
 assert(found_count);memset(out,0xa5,sizeof(out));MwOriginalAIPathSpot saved[3];memcpy(saved,out,sizeof(out));found=true;
 walker.workspace_bytes=work_bytes-1;
 assert(!mw_original_road_walk(&walker,position,direction,15,100,-1,-1,false,out,&found)&&found&&!memcmp(out,saved,sizeof(out)));
 walker.workspace_bytes=work_bytes;walker.workspace=(unsigned char *)work+1;
 assert(!mw_original_road_walk(&walker,position,direction,15,100,-1,-1,false,out,&found)&&found&&!memcmp(out,saved,sizeof(out)));
 walker.workspace=work;walker.seen_bytes=0;
 assert(!mw_original_road_walk(&walker,position,direction,15,100,-1,-1,false,out,&found)&&found&&!memcmp(out,saved,sizeof(out)));
 walker.seen_bytes=(network.segment_count+7)/8;position[0]=NAN;
 assert(!mw_original_road_walk(&walker,position,direction,15,100,-1,-1,false,out,&found)&&found&&!memcmp(out,saved,sizeof(out)));
 position[0]=0;
 assert(!mw_original_road_walk(&walker,NULL,direction,15,100,-1,-1,false,out,&found)&&found&&!memcmp(out,saved,sizeof(out)));
 assert(!mw_original_road_walk(&walker,position,NULL,15,100,-1,-1,false,out,&found)&&found&&!memcmp(out,saved,sizeof(out)));
 walker.workspace=NULL;
 assert(!mw_original_road_walk(&walker,position,direction,15,100,-1,-1,false,out,&found)&&found&&!memcmp(out,saved,sizeof(out)));
 walker.workspace=work;
 assert(!mw_original_road_walk(&walker,work,direction,15,100,-1,-1,false,out,&found)&&found&&!memcmp(out,saved,sizeof(out)));
 free(work);free(starts);free(seen);free(grid_data);free(network_data);return 0;
}
