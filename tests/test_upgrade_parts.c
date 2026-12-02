#include "mw_upgrade_parts.h"
#include <assert.h>
#include <string.h>
static void put(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static void checksum(unsigned char *p,size_t bytes){put(p+12,crc(p+16,bytes-16));}
int main(void){
 unsigned char data[228]={0};memcpy(data,"NUP1",4);put(data+4,1);put(data+8,sizeof(data));
 put(data+16,2);put(data+20,128);put(data+24,40);put(data+28,5);
 for(unsigned i=0;i<2;i++){
  unsigned char *r=data+128+i*40;put(r,123);put(r+4,i?6:0);
  for(unsigned j=2;j<7;j++)put(r+j*4,100+j);
  put(r+28,3);put(r+32,i?3:2);put(r+36,i?216:208);
 }
 put(data+208,11);put(data+212,12);put(data+216,21);put(data+220,22);put(data+224,23);checksum(data,sizeof(data));
 MwUpgradeParts p={0};assert(mw_upgrade_parts_open(&p,data,sizeof(data)));
 MwUpgradePart part={0};assert(mw_upgrade_parts_get(&p,123,6,&part)&&part.maximum_level==3&&part.reference_count==3);
 MwUpgradePart saved_part=part;assert(!mw_upgrade_parts_get(&p,123,1,&part)&&!memcmp(&part,&saved_part,sizeof(part)));
 uint32_t key=99;assert(mw_upgrade_parts_reference(&p,123,6,2,&key)&&key==23);
 assert(!mw_upgrade_parts_reference(&p,123,6,3,&key)&&key==23);
 MwUpgradeResolved result={0};assert(mw_upgrade_parts_plan(&p,123,0,0,1,&result));
 assert(result.lower_key==11&&result.upper_key==12&&result.plan.fraction>0&&result.plan.fraction<1&&!result.plan.use_upper_directly);
 assert(mw_upgrade_parts_plan(&p,123,6,0,3,&result));
 assert(result.lower_key==22&&result.upper_key==23&&result.plan.use_upper_directly&&result.plan.fraction==1);
 MwUpgradeResolved unchanged=result;assert(!mw_upgrade_parts_plan(&p,123,6,0,4,&result)&&!memcmp(&result,&unchanged,sizeof(result)));
 assert(mw_upgrade_parts_plan(&p,123,6,2,2,&result)&&result.plan.action==MW_UPGRADE_UNCHANGED&&!result.lower_key&&!result.upper_key);
 assert(mw_upgrade_parts_plan(&p,123,6,2,0,&result)&&result.plan.action==MW_UPGRADE_DOWNGRADE&&!result.lower_key&&!result.upper_key);
 MwUpgradeParts saved=p;
 for(size_t n=0;n<sizeof(data);n++)assert(!mw_upgrade_parts_open(&p,data,n)&&!memcmp(&p,&saved,sizeof(p)));
 for(size_t i=0;i<sizeof(data);i++){
  unsigned char bad[228];memcpy(bad,data,sizeof(bad));bad[i]^=1;
  assert(!mw_upgrade_parts_open(&p,bad,sizeof(bad))&&!memcmp(&p,&saved,sizeof(p)));
 }
 const unsigned offsets[]={16,20,24,28,128,132,136,140,144,148,152,160,164,168,172,200,204};
 for(unsigned i=0;i<sizeof(offsets)/sizeof(offsets[0]);i++){
  unsigned char bad[228];memcpy(bad,data,sizeof(bad));put(bad+offsets[i],0xffffffffu);checksum(bad,sizeof(bad));
  /* Key/field hashes have no numeric upper bound; those alone remain valid. */
  bool metadata=offsets[i]<128||offsets[i]==132||offsets[i]==160||offsets[i]==164||offsets[i]==172||offsets[i]>=200;
  if(metadata)assert(!mw_upgrade_parts_open(&p,bad,sizeof(bad))&&!memcmp(&p,&saved,sizeof(p)));
 }
 put(data+224,0);checksum(data,sizeof(data));assert(mw_upgrade_parts_open(&p,data,sizeof(data)));
 unchanged=result;assert(!mw_upgrade_parts_plan(&p,123,6,0,1,&result)&&!memcmp(&result,&unchanged,sizeof(result)));
 return 0;
}
