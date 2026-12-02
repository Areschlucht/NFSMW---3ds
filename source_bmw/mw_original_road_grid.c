#include "mw_original_road_grid.h"
#include <math.h>
#include <string.h>
static uint32_t le(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t be(const unsigned char *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static uint32_t half(const unsigned char *p){return (uint32_t)p[0]<<8|p[1];}
static float real(const unsigned char *p){uint32_t v=be(p);float f;memcpy(&f,&v,4);return f;}
static float f32(float f){volatile float v=f;return v;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
bool mw_original_road_grid_open(MwOriginalRoadGrid *out,const void *data,size_t bytes){
 if(!out||!data||bytes<148||bytes>4194304)return false;
 const unsigned char *p=data;uint32_t x=le(p+16),z=le(p+20),n=le(p+24),at=le(p+32),length=le(p+36);
 if(memcmp(p,"NRG1",4)||le(p+4)!=1||le(p+8)!=bytes||le(p+12)!=crc(p+16,bytes-16)||
    !x||!z||(uint64_t)x*z>65536||!n||n>x*z||le(p+28)!=128||at!=128+x*z*4||
    bytes!=(uint64_t)at+length||be(p+88)!=z||be(p+92)!=x)return false;
 for(unsigned i=40;i<64;i++)if(p[i])return false;
 for(unsigned i=0;i<6;i++)if(!isfinite(real(p+64+i*4)))return false;
 if(real(p+80)<=0||real(p+84)<=0||real(p+84)!=f32(1.0f/real(p+80)))return false;
 uint32_t seen=0,start=at;
 while(at<bytes){
  if(bytes-at<20)return false;
  const unsigned char *r=p+at;uint32_t cell=half(r+4),sum=0;
  if(cell>=x*z||le(p+128+cell*4)!=at)return false;
  for(unsigned i=0;i<4;i++){if(half(r+12+i*2)!=sum*4)return false;sum+=r[8+i];}
  if((uint64_t)at+20+sum*4>bytes)return false;
  at+=20+sum*4;seen++;
 }
 if(at!=bytes||seen!=n)return false;
 uint32_t mapped=0;
 for(uint32_t i=0;i<x*z;i++){uint32_t off=le(p+128+i*4);if(off){mapped++;if(off<start||off>=bytes||bytes-off<20||half(p+off+4)!=i)return false;}}
 if(mapped!=n)return false;
 *out=(MwOriginalRoadGrid){p,bytes,x,z,x*z,n};return true;
}
static bool coordinate(float value,float origin,float inverse,uint32_t limit,uint32_t *out){
 float scaled=f32(f32(value-origin)*inverse);
 /* Source fctiwz-indefinite/FPSCR is deliberately outside this interface. */
 if(!isfinite(scaled)||scaled<-2147483648.0f||scaled>=2147483648.0f)return false;
 uint32_t v=(uint32_t)(int32_t)scaled;
 if(v>=limit)v=v>0x7ffffffeu?0:limit-1;
 *out=v;return true;
}
bool mw_original_road_grid_box(const MwOriginalRoadGrid *g,const float minimum[3],const float maximum[3],uint32_t *out,size_t capacity,size_t *count){
 if(!g||!g->data||!minimum||!maximum||!out||!count)return false;
 uint32_t x0,x1,z0,z1;const unsigned char *h=g->data+64;float inverse=real(h+20);
 if(!coordinate(minimum[0],real(h),inverse,g->columns_x,&x0)||!coordinate(maximum[0],real(h),inverse,g->columns_x,&x1)||
    !coordinate(minimum[2],real(h+8),inverse,g->rows_z,&z0)||!coordinate(maximum[2],real(h+8),inverse,g->rows_z,&z1))return false;
 if(x0>x1){uint32_t t=x0;x0=x1;x1=t;}if(z0>z1){uint32_t t=z0;z0=z1;z1=t;}
 if(x1-x0>20)x1=x0;
 if(z1-z0>20)z1=z0;
 size_t needed=(size_t)(x1-x0+1)*(z1-z0+1);if(capacity<needed)return false;
 size_t at=0;for(uint32_t x=x0;x<=x1;x++)for(uint32_t z=z0;z<=z1;z++)out[at++]=z*g->columns_x+x;
 *count=at;return true;
}
bool mw_original_road_grid_find(const MwOriginalRoadGrid *g,const float position[3],float radius,uint32_t *out,size_t capacity,size_t *count){
 if(!position||!isfinite(radius))return false;
 float minimum[3]={f32(position[0]-radius),0,f32(position[2]-radius)},maximum[3]={f32(position[0]+radius),0,f32(position[2]+radius)};
 return mw_original_road_grid_box(g,minimum,maximum,out,capacity,count);
}
bool mw_original_road_grid_segments(const MwOriginalRoadGrid *g,uint32_t cell,const unsigned char **references,uint32_t *count){
 if(!g||!g->data||!references||!count||cell>=g->cell_count)return false;
 uint32_t at=le(g->data+128+cell*4);
 if(!at){*references=NULL;*count=0;return true;}
 const unsigned char *r=g->data+at;*references=r+20+half(r+18);*count=r[11];return true;
}
