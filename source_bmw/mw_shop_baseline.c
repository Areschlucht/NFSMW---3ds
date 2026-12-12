#include "mw_shop_baseline.h"
#include <string.h>
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static const unsigned char *row(const MwShopBaseline *p,uint32_t bin){return p&&p->data&&bin>=1&&bin<=16?p->data+128+(bin-1)*12:NULL;}
bool mw_shop_baseline_open(MwShopBaseline *out,const void *data,size_t bytes){
 if(!out||!data||bytes<320||bytes>320+1024*4)return false;
 const unsigned char *p=data;uint32_t total=word(p+28);
 if(memcmp(p,"NSB1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||
    word(p+16)!=16||word(p+20)!=128||word(p+24)!=12||total>1024||bytes!=320+(uint64_t)total*4)return false;
 uint32_t next=320;
 for(uint32_t i=0;i<16;i++){
  const unsigned char *r=p+128+i*12;uint32_t n=word(r+8);
  if(word(r)!=i+1||word(r+4)!=next||n>64||(uint64_t)next+(uint64_t)n*4>bytes)return false;
  next+=n*4;
 }
 if(next!=bytes)return false;
 *out=(MwShopBaseline){p,bytes};return true;
}
bool mw_shop_baseline_count(const MwShopBaseline *p,uint32_t bin,uint32_t *out){
 const unsigned char *r=row(p,bin);if(!r||!out)return false;*out=word(r+8);return true;
}
bool mw_shop_baseline_key(const MwShopBaseline *p,uint32_t bin,uint32_t index,uint32_t *out){
 const unsigned char *r=row(p,bin);if(!r||!out||index>=word(r+8))return false;
 *out=word(p->data+word(r+4)+index*4);return true;
}
bool mw_shop_baseline_plan(const MwShopBaseline *p,uint32_t bin,MwShopBaselineCommand *out,size_t capacity,size_t *count){
 uint32_t n;if(!out||!count||!mw_shop_baseline_count(p,bin,&n))return false;
 size_t needed=1;for(uint32_t i=0;i<n;i++){uint32_t key;if(!mw_shop_baseline_key(p,bin,i,&key))return false;if(key)needed++;}
 if(capacity<needed)return false;
 out[0]=(MwShopBaselineCommand){MW_SHOP_BASELINE_CLEAR_NEW,0};size_t at=1;
 for(uint32_t i=0;i<n;i++){uint32_t key=word(p->data+word(row(p,bin)+4)+i*4);if(key)out[at++]=(MwShopBaselineCommand){MW_SHOP_BASELINE_AWARD_KEY,key};}
 *count=at;return true;
}
