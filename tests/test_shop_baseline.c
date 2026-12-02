#include "mw_shop_baseline.h"
#include "mw_shop_prices.h"
#include <assert.h>
#include <string.h>
static void put(unsigned char *p,uint32_t v){p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24);}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static void checksum(unsigned char *p){put(p+12,crc(p+16,320+16-16));}
static void make(unsigned char *p){
 memset(p,0,336);memcpy(p,"NSB1",4);put(p+4,1);put(p+8,336);put(p+16,16);put(p+20,128);put(p+24,12);put(p+28,4);
 for(unsigned i=0;i<16;i++){put(p+128+i*12,i+1);put(p+132+i*12,i?336:320);put(p+136+i*12,i?0:4);}
 put(p+320,42);put(p+324,0);put(p+328,42);put(p+332,99);checksum(p);
}
int main(void){
 unsigned char data[336];make(data);MwShopBaseline p={0};assert(mw_shop_baseline_open(&p,data,sizeof(data)));
 uint32_t n=99,key=99;assert(mw_shop_baseline_count(&p,1,&n)&&n==4);assert(mw_shop_baseline_key(&p,1,1,&key)&&key==0);
 assert(!mw_shop_baseline_key(&p,1,4,&key)&&key==0);assert(!mw_shop_baseline_count(&p,17,&n)&&n==4);
 MwShopBaselineCommand commands[5];memset(commands,0xa5,sizeof(commands));size_t count=99;
 MwShopBaselineCommand unchanged[5];memcpy(unchanged,commands,sizeof(commands));
 assert(!mw_shop_baseline_plan(&p,1,commands,3,&count)&&count==99&&!memcmp(commands,unchanged,sizeof(commands)));
 assert(mw_shop_baseline_plan(&p,1,commands,5,&count)&&count==4);
 assert(commands[0].kind==MW_SHOP_BASELINE_CLEAR_NEW&&!commands[0].key);
 assert(commands[1].kind==MW_SHOP_BASELINE_AWARD_KEY&&commands[1].key==42);
 assert(commands[2].kind==MW_SHOP_BASELINE_AWARD_KEY&&commands[2].key==42);
 assert(commands[3].kind==MW_SHOP_BASELINE_AWARD_KEY&&commands[3].key==99);
 assert(mw_shop_baseline_plan(&p,16,commands,1,&count)&&count==1&&commands[0].kind==MW_SHOP_BASELINE_CLEAR_NEW);
 MwShopBaseline saved=p;
 for(size_t bytes=0;bytes<sizeof(data);bytes++)assert(!mw_shop_baseline_open(&p,data,bytes)&&!memcmp(&p,&saved,sizeof(p)));
 for(unsigned at=0;at<sizeof(data);at++){
  unsigned char bad[336];memcpy(bad,data,sizeof(bad));bad[at]^=1;
  assert(!mw_shop_baseline_open(&p,bad,sizeof(bad))&&!memcmp(&p,&saved,sizeof(p)));
 }
 const unsigned offsets[]={16,20,24,28,128,132,136,144,148};
 for(unsigned i=0;i<sizeof(offsets)/sizeof(offsets[0]);i++){
  unsigned char bad[336];memcpy(bad,data,sizeof(bad));put(bad+offsets[i],0xffffffffu);checksum(bad);
  assert(!mw_shop_baseline_open(&p,bad,sizeof(bad))&&!memcmp(&p,&saved,sizeof(p)));
 }
 MwShopUnlockBank bank,old;for(size_t i=0;i<sizeof(bank);i++)((unsigned char *)&bank)[i]=(unsigned char)(i*13);
 bank.initialized=false;old=bank;assert(!mw_shop_unlock_clear_new(&bank)&&!memcmp(&bank,&old,sizeof(bank)));
 bank.initialized=true;old=bank;assert(mw_shop_unlock_clear_new(&bank));
 for(unsigned i=0;i<57;i++)for(unsigned j=0;j<8;j++)assert(bank.records[i][j]==(j==1||j==5?255:old.records[i][j]));
 assert(!memcmp(bank.maximum,old.maximum,57)&&bank.initialized);
 return 0;
}
