#include "mw_performance_bank.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static void checksum(unsigned char *p,size_t n){put(p+12,crc(p+16,n-16));}
int main(int argc,char **argv){
 assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f&&!fseek(f,0,SEEK_END));long end=ftell(f);assert(end>0);rewind(f);
 size_t bytes=(size_t)end;unsigned char *data=malloc(bytes),*bad=malloc(bytes);assert(data&&bad&&fread(data,1,bytes,f)==bytes);fclose(f);
 MwPerformanceBank bank={0};assert(mw_performance_bank_open(&bank,data,bytes)&&bank.count==5);MwPerformanceBank unchanged=bank;
 for(size_t n=0;n<bytes;n++)assert(!mw_performance_bank_open(&bank,data,n)&&!memcmp(&bank,&unchanged,sizeof(bank)));
 for(size_t i=0;i<bytes;i+=31){memcpy(bad,data,bytes);bad[i]^=1;assert(!mw_performance_bank_open(&bank,bad,bytes)&&!memcmp(&bank,&unchanged,sizeof(bank)));}
 for(uint32_t i=0;i<bank.count;i++){
  const unsigned char *r=data+128+i*40;uint32_t key=word(r),levels[7]={0};MwPerformanceProfile profile;
  assert(mw_performance_bank_assemble(&bank,key,levels,&profile));
  assert(!memcmp(profile.runtime,data+word(r+4),1084)&&!memcmp(profile.owner,data+word(r+8),112)&&!memcmp(profile.body,data+word(r+12),352));
  assert(!memcmp(profile.wheels,profile.runtime+128,336)&&!memcmp(profile.mechanical,profile.runtime+464,156));
  for(unsigned t=0;t<7;t++)assert(mw_performance_bank_maximum(&bank,key,t,levels+t));
  assert(mw_performance_bank_assemble(&bank,key,levels,&profile));
  assert(word(profile.runtime+12)==crc(profile.runtime+16,1068)&&word(profile.owner+12)==crc(profile.owner+16,96));
  assert(word(profile.wheels+12)==crc(profile.wheels+16,320)&&word(profile.mechanical+12)==crc(profile.mechanical+16,140));
  MwPerformanceProfile saved=profile;levels[6]++;
  assert(!mw_performance_bank_assemble(&bank,key,levels,&profile)&&!memcmp(&profile,&saved,sizeof(profile)));
  assert(!mw_performance_bank_assemble(&bank,0,levels,&profile)&&!memcmp(&profile,&saved,sizeof(profile)));
 }
 /* CRC-repaired malformed canonical offsets/counts must reach their checks. */
 const unsigned offsets[]={16,20,24,28,128+4,128+8,128+12,128+16,128+20,128+36};
 for(unsigned i=0;i<sizeof(offsets)/sizeof(offsets[0]);i++){
  memcpy(bad,data,bytes);put(bad+offsets[i],0xffffffffu);checksum(bad,bytes);
  assert(!mw_performance_bank_open(&bank,bad,bytes)&&!memcmp(&bank,&unchanged,sizeof(bank)));
 }
 /* Forge cross-role byte ownership with a repaired outer CRC. */
 uint32_t first_offset=UINT32_MAX;bool overlap_checked=false;
 for(uint32_t i=0;i<unchanged.count&&!overlap_checked;i++){
  const unsigned char *r=data+128+i*40;uint32_t role_at=word(r+16);first_offset=UINT32_MAX;
  for(unsigned t=0;t<7&&!overlap_checked;t++){
   const unsigned char *role=data+role_at+t*16;if(!word(role+4))continue;
   const unsigned char *variant=data+word(role+12)+16;uint32_t n=word(variant+4),at=word(variant+8);if(!n)continue;
   unsigned offset=(unsigned)data[at]|(unsigned)data[at+1]<<8;
   if(first_offset==UINT32_MAX)first_offset=offset;
   else{
    memcpy(bad,data,bytes);bad[at]=(unsigned char)first_offset;bad[at+1]=(unsigned char)(first_offset>>8);checksum(bad,bytes);
    assert(!mw_performance_bank_open(&bank,bad,bytes)&&!memcmp(&bank,&unchanged,sizeof(bank)));overlap_checked=true;
   }
  }
 }
 assert(overlap_checked);free(bad);free(data);return 0;
}
