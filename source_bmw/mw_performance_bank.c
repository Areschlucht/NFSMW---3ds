#include "mw_performance_bank.h"
#include <string.h>
enum {COMBINED=MW_PERFORMANCE_RUNTIME_BYTES+MW_PERFORMANCE_OWNER_BYTES};
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static void put(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static bool checksum(const unsigned char *p,size_t n){return n>=16&&word(p+8)==n&&word(p+12)==crc(p+16,n-16);}
static bool excluded(unsigned at){return (at>=12&&at<16)||(at>=140&&at<144)||(at>=476&&at<480)||(at>=1096&&at<1100);}
static bool base(const unsigned char *p,const unsigned char *r){
 const unsigned char *nvr=p+word(r+4),*nvp=p+word(r+8),*nbs=p+word(r+12);
 return !memcmp(nvr,"NVR1",4)&&word(nvr+4)==2&&checksum(nvr,1084)&&word(nvr+16)==word(r)&&
  !memcmp(nvr+128,"NDP1",4)&&checksum(nvr+128,336)&&!memcmp(nvr+464,"MMP1",4)&&checksum(nvr+464,156)&&
  !memcmp(nvp,"NVP1",4)&&word(nvp+4)==1&&checksum(nvp,112)&&word(nvp+16)==word(r)&&
  !memcmp(nbs,"NBS1",4)&&word(nbs+4)==1&&checksum(nbs,352)&&word(nbs+16)==word(r)&&
  word(nvr+12)==word(r+24)&&word(nvp+12)==word(r+28)&&word(nbs+12)==word(r+32)&&
  !memcmp(nvr+64,p+32,32)&&!memcmp(nvr+96,p+64,32)&&!memcmp(nvr+32,p+96,32)&&
  !memcmp(nvp+32,p+32,32)&&!memcmp(nvp+64,p+64,32)&&!memcmp(nbs+32,p+32,32);
}
bool mw_performance_bank_open(MwPerformanceBank *out,const void *data,size_t bytes){
 if(!out||!data||bytes<128+40+112+7*16+1084+112+352||bytes>4*1024*1024)return false;
 const unsigned char *p=data;uint32_t count=word(p+16);
 if(memcmp(p,"NPB1",4)||word(p+4)!=1||!checksum(p,bytes)||!count||count>256||
    word(p+20)!=128||word(p+24)!=40||word(p+28)!=7)return false;
 uint64_t next=128+(uint64_t)count*40;uint32_t previous=0;
 for(uint32_t i=0;i<count;i++){
  const unsigned char *r=p+128+i*40;uint32_t key=word(r),at=word(r+16);
  if(!key||key<=previous||at!=next||word(r+20)!=7||word(r+36)||next+112>bytes)return false;
  previous=key;next+=112;unsigned char owned[COMBINED]={0};
  for(uint32_t type=0;type<7;type++){
   const unsigned char *t=p+at+type*16;uint32_t maximum=word(t+4),variants=word(t+8),v_at=word(t+12);
   if(word(t)!=type||maximum>8||variants!=maximum+1||v_at!=next||next+(uint64_t)variants*16>bytes)return false;
   next+=(uint64_t)variants*16;
   for(uint32_t level=0;level<variants;level++){
    const unsigned char *v=p+v_at+level*16;uint32_t n=word(v+4),patch=word(v+8);
    if(word(v)!=level||n>COMBINED||word(v+12)||patch!=next||(!level&&n)||next+(uint64_t)n*4>bytes)return false;
    next+=(uint64_t)n*4;unsigned last=0;
    for(uint32_t j=0;j<n;j++){
     const unsigned char *entry=p+patch+j*4;unsigned offset=(unsigned)entry[0]|(unsigned)entry[1]<<8;
     if(offset>=COMBINED||excluded(offset)||entry[3]||(j&&offset<=last)||
        (owned[offset]&&owned[offset]!=type+1))return false;
     last=offset;owned[offset]=(unsigned char)(type+1);
    }
   }
  }
  if(word(r+4)!=next||next+1084>bytes)return false;
  next+=1084;
  if(word(r+8)!=next||next+112>bytes)return false;
  next+=112;
  if(word(r+12)!=next||next+352>bytes)return false;
  next+=352;
  if(!base(p,r))return false;
 }
 if(next!=bytes)return false;
 *out=(MwPerformanceBank){p,bytes,count};return true;
}
static const unsigned char *find(const MwPerformanceBank *p,uint32_t key){
 if(!p||!p->data||!key)return NULL;
 uint32_t lo=0,hi=p->count;
 while(lo<hi){uint32_t mid=lo+(hi-lo)/2;const unsigned char *r=p->data+128+mid*40;uint32_t k=word(r);
  if(k<key)lo=mid+1;else if(k>key)hi=mid;else return r;
 }return NULL;
}
bool mw_performance_bank_maximum(const MwPerformanceBank *p,uint32_t key,uint32_t type,uint32_t *out){
 const unsigned char *r=find(p,key);if(!r||type>=7||!out)return false;
 *out=word(p->data+word(r+16)+type*16+4);return true;
}
bool mw_performance_bank_assemble(const MwPerformanceBank *p,uint32_t key,const uint32_t levels[7],MwPerformanceProfile *out){
 const unsigned char *r=find(p,key);if(!r||!levels||!out)return false;
 MwPerformanceProfile profile={.physical_key=key};
 memcpy(profile.runtime,p->data+word(r+4),1084);memcpy(profile.owner,p->data+word(r+8),112);memcpy(profile.body,p->data+word(r+12),352);
 for(uint32_t type=0;type<7;type++){
  const unsigned char *t=p->data+word(r+16)+type*16;uint32_t level=levels[type];
  if(level>word(t+4))return false;
  const unsigned char *v=p->data+word(t+12)+level*16;
  for(uint32_t i=0;i<word(v+4);i++){
   const unsigned char *entry=p->data+word(v+8)+i*4;unsigned offset=(unsigned)entry[0]|(unsigned)entry[1]<<8;
   if(offset<1084)profile.runtime[offset]=entry[2];else profile.owner[offset-1084]=entry[2];
  }
  profile.levels[type]=level;
 }
 put(profile.runtime+140,crc(profile.runtime+144,336-16));
 put(profile.runtime+476,crc(profile.runtime+480,156-16));
 put(profile.owner+12,crc(profile.owner+16,112-16));
 put(profile.runtime+12,crc(profile.runtime+16,1084-16));
 memcpy(profile.wheels,profile.runtime+128,336);memcpy(profile.mechanical,profile.runtime+464,156);
 *out=profile;return true;
}
