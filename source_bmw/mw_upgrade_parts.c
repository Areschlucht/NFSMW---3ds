#include "mw_upgrade_parts.h"
#include <string.h>
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int32_t signed_word(const unsigned char *p){uint32_t v=word(p);return v<=INT32_MAX?(int32_t)v:-1-(int32_t)(UINT32_MAX-v);}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
bool mw_upgrade_parts_open(MwUpgradeParts *out,const void *data,size_t bytes){
 if(!out||!data||bytes<172||bytes>131072)return false;
 const unsigned char *p=data;uint32_t n=word(p+16),refs=word(p+28);
 if(memcmp(p,"NUP1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||
    !n||n>2048||word(p+20)!=128||word(p+24)!=40||refs>8192||bytes!=128+(uint64_t)n*40+(uint64_t)refs*4)return false;
 for(unsigned i=96;i<128;i++)if(p[i])return false;
 uint32_t next=128+n*40,previous=0,previous_type=0;
 for(uint32_t i=0;i<n;i++){
  const unsigned char *r=p+128+i*40;uint32_t key=word(r),type=word(r+4),count=word(r+32);
  if(!key||type>6||(i&&(key<previous||(key==previous&&type<=previous_type)))||
     !word(r+8)||!word(r+12)||!word(r+16)||!word(r+20)||!word(r+24)||
     !count||count>16||word(r+36)!=next||(uint64_t)next+count*4>bytes)return false;
  previous=key;previous_type=type;next+=count*4;
 }
 if(next!=bytes)return false;
 *out=(MwUpgradeParts){p,bytes,n};return true;
}
static const unsigned char *find(const MwUpgradeParts *p,uint32_t key,uint32_t type){
 if(!p||!p->data||!key||type>6)return NULL;
 uint32_t lo=0,hi=p->count;
 while(lo<hi){uint32_t mid=lo+(hi-lo)/2;const unsigned char *r=p->data+128+mid*40;uint32_t k=word(r),t=word(r+4);
  if(k<key||(k==key&&t<type))lo=mid+1;
  else if(k>key||t>type)hi=mid;
  else return r;
 }
 return NULL;
}
bool mw_upgrade_parts_get(const MwUpgradeParts *p,uint32_t key,uint32_t type,MwUpgradePart *out){
 const unsigned char *r=find(p,key,type);if(!r||!out)return false;
 *out=(MwUpgradePart){word(r),word(r+4),word(r+8),word(r+12),word(r+16),word(r+20),word(r+24),signed_word(r+28),word(r+32)};return true;
}
bool mw_upgrade_parts_reference(const MwUpgradeParts *p,uint32_t key,uint32_t type,uint32_t index,uint32_t *out){
 const unsigned char *r=find(p,key,type);if(!r||!out||index>=word(r+32))return false;
 *out=word(p->data+word(r+36)+index*4);return true;
}
bool mw_upgrade_parts_plan(const MwUpgradeParts *p,uint32_t key,uint32_t type,int32_t current,int32_t requested,MwUpgradeResolved *out){
 MwUpgradeResolved s={0};
 if(!out||!mw_upgrade_parts_get(p,key,type,&s.part)||
    !mw_upgrade_plan(current,requested,s.part.maximum_level,s.part.reference_count,&s.plan))return false;
 if(s.plan.action==MW_UPGRADE_BLEND&&
    (!mw_upgrade_parts_reference(p,key,type,s.plan.lower_index,&s.lower_key)||!s.lower_key||
     !mw_upgrade_parts_reference(p,key,type,s.plan.upper_index,&s.upper_key)||!s.upper_key))return false;
 *out=s;return true;
}
