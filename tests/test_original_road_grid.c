#include "mw_original_road_grid.h"
#include <assert.h>
#include <math.h>
#include <string.h>
static void put(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static void be(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(24-i*8));}
static void real(unsigned char *p,float value){uint32_t v;memcpy(&v,&value,4);be(p,v);}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static void checksum(unsigned char *p,size_t n){put(p+12,crc(p+16,n-16));}
static void packet(unsigned char *p){
 memset(p,0,208);memcpy(p,"NRG1",4);put(p+4,1);put(p+8,208);put(p+16,3);put(p+20,4);put(p+24,1);put(p+28,128);put(p+32,176);put(p+36,32);
 real(p+76,1);real(p+80,64);real(p+84,1.0f/64);be(p+88,4);be(p+92,3);
 put(p+128+5*4,176);p[176+5]=5;p[176+8]=1;p[176+11]=2;p[176+15]=4;p[176+17]=4;p[176+19]=4;
 be(p+196,0x1234);be(p+200,7);be(p+204,9);checksum(p,208);
}
int main(void){
 unsigned char data[208];packet(data);MwOriginalRoadGrid grid={0};assert(mw_original_road_grid_open(&grid,data,sizeof(data)));
 assert(grid.columns_x==3&&grid.rows_z==4&&grid.cell_count==12&&grid.node_count==1);
 uint32_t out[16],before[16];memset(out,0xa5,sizeof(out));memcpy(before,out,sizeof(out));size_t n=99;
 const float min[3]={0,100,0},max[3]={128,-100,192};
 assert(!mw_original_road_grid_box(&grid,min,max,out,11,&n)&&n==99&&!memcmp(out,before,sizeof(out)));
 assert(mw_original_road_grid_box(&grid,min,max,out,16,&n)&&n==12);
 const uint32_t expected[12]={0,3,6,9,1,4,7,10,2,5,8,11};assert(!memcmp(out,expected,sizeof(expected)));
 assert(mw_original_road_grid_box(&grid,max,min,out,16,&n)&&n==12&&!memcmp(out,expected,sizeof(expected)));
 assert(mw_original_road_grid_find(&grid,(float[3]){64,0,64},25,out,16,&n)&&n==4);
 const uint32_t radius[4]={0,3,1,4};assert(!memcmp(out,radius,sizeof(radius)));
 assert(mw_original_road_grid_find(&grid,(float[3]){100000,0,100000},0,out,16,&n)&&n==1&&out[0]==11);
 assert(mw_original_road_grid_find(&grid,(float[3]){-100000,0,-100000},0,out,16,&n)&&n==1&&out[0]==0);
 memcpy(before,out,sizeof(out));n=77;
 assert(!mw_original_road_grid_find(&grid,(float[3]){NAN,0,0},25,out,16,&n)&&n==77&&!memcmp(before,out,sizeof(out)));
 assert(!mw_original_road_grid_find(&grid,min,INFINITY,out,16,&n)&&n==77);
 const unsigned char *refs=(void *)1;uint32_t count=99;
 assert(mw_original_road_grid_segments(&grid,5,&refs,&count)&&refs==data+200&&count==2&&refs[3]==7&&refs[7]==9);
 assert(mw_original_road_grid_segments(&grid,0,&refs,&count)&&!refs&&!count);
 refs=(void *)1;count=99;assert(!mw_original_road_grid_segments(&grid,12,&refs,&count)&&refs==(void *)1&&count==99);
 MwOriginalRoadGrid saved=grid;
 for(size_t i=0;i<sizeof(data);i++){
  assert(!mw_original_road_grid_open(&grid,data,i)&&!memcmp(&grid,&saved,sizeof(grid)));
  unsigned char bad[208];memcpy(bad,data,sizeof(bad));bad[i]^=1;
  assert(!mw_original_road_grid_open(&grid,bad,sizeof(bad))&&!memcmp(&grid,&saved,sizeof(grid)));
 }
 const unsigned metadata[]={16,20,24,28,32,36,128+5*4};
 for(unsigned i=0;i<sizeof(metadata)/sizeof(metadata[0]);i++){
  unsigned char bad[208];memcpy(bad,data,sizeof(bad));put(bad+metadata[i],0xffffffffu);checksum(bad,sizeof(bad));
  assert(!mw_original_road_grid_open(&grid,bad,sizeof(bad))&&!memcmp(&grid,&saved,sizeof(grid)));
 }
 /* An extra table pointer into the middle of a valid node must not become
    a phantom node with unchecked tail offsets after a repaired CRC. */
 unsigned char phantom[208];memcpy(phantom,data,sizeof(phantom));put(phantom+128,184);checksum(phantom,sizeof(phantom));
 assert(!mw_original_road_grid_open(&grid,phantom,sizeof(phantom))&&!memcmp(&grid,&saved,sizeof(grid)));
 return 0;
}
