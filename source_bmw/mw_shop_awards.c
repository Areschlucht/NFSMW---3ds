#include "mw_shop_awards.h"
#include <string.h>
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
bool mw_shop_awards_open(MwShopAwards *out,const void *data,size_t bytes){
 if(!out||!data||bytes<145||bytes>65536)return false;
 const unsigned char *p=data;uint32_t n=word(p+16),strings=word(p+28);
 if(memcmp(p,"NSA1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||
    !n||n>1024||word(p+20)!=128||word(p+24)!=16||strings!=128+n*16||strings>=bytes)return false;
 uint32_t previous=0;
 for(uint32_t i=0;i<n;i++){
  const unsigned char *r=p+128+i*16;uint32_t key=word(r),at=word(r+4);
  if(key<=previous||word(r+12)||at<strings||at>=bytes||!p[at])return false;
  previous=key;unsigned length=0;
  while(at+length<bytes&&p[at+length]){
   if(p[at+length]<33||p[at+length]>126||++length>31)return false;
  }
  if(at+length>=bytes)return false;
 }
 *out=(MwShopAwards){p,bytes,n};return true;
}
bool mw_shop_awards_find(const MwShopAwards *p,uint32_t key,MwShopAward *out){
 if(!p||!p->data||!out||!key)return false;
 uint32_t lo=0,hi=p->count;
 while(lo<hi){uint32_t mid=lo+(hi-lo)/2;const unsigned char *r=p->data+128+mid*16;uint32_t found=word(r);
  if(found<key)lo=mid+1;
  else if(found>key)hi=mid;
  else{uint32_t bits=word(r+8);int32_t level=bits<=INT32_MAX?(int32_t)bits:-1-(int32_t)(UINT32_MAX-bits);
   *out=(MwShopAward){key,level,(const char *)p->data+word(r+4)};return true;}
 }
 return false;
}
bool mw_shop_baseline_apply_parts(const MwShopBaseline *baseline,const MwShopAwards *awards,
 uint32_t bin,const MwShopUnlockBank *committed,MwShopUnlockBank *out){
 uint32_t count;
 if(!baseline||!baseline->data||!awards||!awards->data||!committed||!committed->initialized||!out||
    memcmp(baseline->data+32,awards->data+32,96)||!mw_shop_baseline_count(baseline,bin,&count))return false;
 MwShopUnlockBank trial=*committed;if(!mw_shop_unlock_clear_new(&trial))return false;
 for(uint32_t i=0;i<count;i++){
  uint32_t key;if(!mw_shop_baseline_key(baseline,bin,i,&key))return false;
  if(!key)continue;
  MwShopAward award;bool applied;
  if(!mw_shop_awards_find(awards,key,&award)||!mw_shop_award_upgrade(&trial,award.type,award.level,&applied))return false;
 }
 *out=trial;return true;
}
