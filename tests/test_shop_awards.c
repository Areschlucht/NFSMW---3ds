#include "mw_shop_awards.h"
#include <assert.h>
#include <string.h>
static void put(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static void checksum(unsigned char *p,size_t bytes){put(p+12,crc(p+16,bytes-16));}
int main(void){
 unsigned char data[174]={0};memcpy(data,"NSA1",4);put(data+4,1);put(data+8,sizeof(data));
 put(data+16,2);put(data+20,128);put(data+24,16);put(data+28,160);
 put(data+128,42);put(data+132,160);put(data+136,2);
 put(data+144,99);put(data+148,167);put(data+152,1);
 memcpy(data+160,"engine\0brakes\0",14);checksum(data,sizeof(data));
 MwShopAwards awards={0};assert(mw_shop_awards_open(&awards,data,sizeof(data)));
 MwShopAward award={0};assert(mw_shop_awards_find(&awards,42,&award)&&award.level==2&&!strcmp(award.type,"engine"));
 MwShopAward saved=award;assert(!mw_shop_awards_find(&awards,100,&award)&&!memcmp(&award,&saved,sizeof(award)));
 MwShopAwards unchanged=awards;
 for(size_t n=0;n<sizeof(data);n++)assert(!mw_shop_awards_open(&awards,data,n)&&!memcmp(&awards,&unchanged,sizeof(awards)));
 for(size_t i=0;i<sizeof(data);i++){
  unsigned char bad[174];memcpy(bad,data,sizeof(bad));bad[i]^=1;
  assert(!mw_shop_awards_open(&awards,bad,sizeof(bad))&&!memcmp(&awards,&unchanged,sizeof(awards)));
 }
 unsigned char baseline_data[336]={0};memcpy(baseline_data,"NSB1",4);put(baseline_data+4,1);put(baseline_data+8,sizeof(baseline_data));
 put(baseline_data+16,16);put(baseline_data+20,128);put(baseline_data+24,12);put(baseline_data+28,4);
 for(unsigned i=0;i<16;i++){put(baseline_data+128+i*12,i+1);put(baseline_data+132+i*12,i?336:320);put(baseline_data+136+i*12,i?0:4);}
 put(baseline_data+320,42);put(baseline_data+324,0);put(baseline_data+328,42);put(baseline_data+332,99);checksum(baseline_data,sizeof(baseline_data));
 MwShopBaseline baseline={0};assert(mw_shop_baseline_open(&baseline,baseline_data,sizeof(baseline_data)));
 MwShopUnlockBank before,after,expected;mw_shop_unlock_default(&before);expected=before;
 bool applied;assert(mw_shop_unlock_clear_new(&expected));
 assert(mw_shop_award_upgrade(&expected,"engine",2,&applied)&&applied);
 assert(mw_shop_award_upgrade(&expected,"engine",2,&applied)&&applied);
 assert(mw_shop_award_upgrade(&expected,"brakes",1,&applied)&&applied);
 assert(mw_shop_baseline_apply_parts(&baseline,&awards,1,&before,&after)&&!memcmp(&expected,&after,sizeof(after)));
 /* Failure after earlier valid awards must preserve the complete output. */
 MwShopUnlockBank sentinel=after;put(baseline_data+332,100);checksum(baseline_data,sizeof(baseline_data));
 assert(!mw_shop_baseline_apply_parts(&baseline,&awards,1,&before,&after)&&!memcmp(&after,&sentinel,sizeof(after)));
 put(baseline_data+332,99);baseline_data[32]=1;checksum(baseline_data,sizeof(baseline_data));
 assert(!mw_shop_baseline_apply_parts(&baseline,&awards,1,&before,&after)&&!memcmp(&after,&sentinel,sizeof(after)));
 baseline_data[32]=0;checksum(baseline_data,sizeof(baseline_data));
 /* Signed source levels and in-place whole-bank publication. */
 put(data+136,0x80000000u);checksum(data,sizeof(data));
 assert(mw_shop_awards_find(&awards,42,&award)&&award.level==INT32_MIN);
 assert(mw_shop_baseline_apply_parts(&baseline,&awards,1,&after,&after)&&after.records[8][0]==0);
 return 0;
}
