#include "mw_shop_prices.h"
#include <assert.h>
#include <math.h>
#include <string.h>
static void u32(unsigned char *p,uint32_t u){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(u>>(8*i));}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static void seal(unsigned char *p,size_t n){u32(p+12,crc(p+16,n-16));}
int main(void){
 unsigned char raw[160]={0};memcpy(raw,"NSP1",4);u32(raw+4,1);u32(raw+8,sizeof(raw));u32(raw+16,2);u32(raw+20,128);u32(raw+24,16);
 u32(raw+128,4);u32(raw+132,1);float f=1000.75f;uint32_t u;memcpy(&u,&f,4);u32(raw+140,u);
 u32(raw+144,8);u32(raw+148,2);f=5000;memcpy(&u,&f,4);u32(raw+156,u);seal(raw,sizeof(raw));
 MwShopPrices p;assert(mw_shop_prices_open(&p,raw,sizeof(raw)));uint32_t cost=0;
 assert(mw_shop_performance_entity(0)==4&&mw_shop_performance_entity(6)==10&&mw_shop_performance_entity(-1)==0&&mw_shop_performance_entity(7)==0);
 assert(mw_shop_performance_price(&p,0,1,&cost)==1&&cost==1000);
 assert(mw_shop_performance_price(&p,4,2,&cost)==1&&cost==5000);
 assert(mw_shop_price(&p,4,2,&cost)==0&&cost==0);
 cost=123;assert(mw_shop_price(NULL,4,1,&cost)<0&&cost==123);
 assert(mw_shop_performance_price(&p,-1,1,&cost)==0&&cost==0);
 MwShopUnlockState state={.actual_unlock_level=1,.actual_max_part_level=3};bool unlocked=false;
 assert(mw_shop_career_level_unlocked(&state,1,false,&unlocked)&&unlocked);
 assert(mw_shop_career_level_unlocked(&state,2,false,&unlocked)&&!unlocked);
 assert(mw_shop_career_level_unlocked(&state,2,true,&unlocked)&&unlocked);
 assert(mw_shop_career_level_unlocked(&state,7,true,&unlocked)&&!unlocked);
 state.actual_unlock_level=3;assert(mw_shop_career_level_unlocked(&state,7,true,&unlocked)&&unlocked);
 state.profile_e8_bit14=true;assert(mw_shop_career_level_unlocked(&state,100,false,&unlocked)&&unlocked);
 MwShopUnlockBank bank={0};assert(!mw_shop_unlock_apply(&bank,4,2,1));mw_shop_unlock_default(&bank);
 assert(mw_shop_unlock_apply(&bank,4,2,3));assert(mw_shop_career_state(&bank,4,false,false,false,&state)&&state.actual_unlock_level==3&&state.actual_max_part_level==3);
 assert(mw_shop_career_level_unlocked(&state,7,true,&unlocked)&&unlocked);
 assert(mw_shop_unlock_apply(&bank,4,3,1)&&bank.records[4][0]==3&&bank.records[4][4]==1);
 MwShopUnlockBank saved_bank=bank;assert(!mw_shop_unlock_apply(&bank,57,2,1)&&!memcmp(&bank,&saved_bank,sizeof(bank)));
 bool applied=false;assert(mw_shop_award_upgrade(&bank,"engine",2,&applied)&&applied&&bank.records[8][0]==2);
 int32_t global=99;uint32_t quote_cost=99;
 assert(mw_shop_performance_global_level(4,2,1,&global)&&global==3);
 assert(mw_shop_performance_global_level(0,3,1,&global)&&global==1);
 global=99;assert(!mw_shop_performance_global_level(4,5,1,&global)&&global==99);
 assert(!mw_shop_performance_global_level(4,2,0,&global)&&global==99);
 assert(!mw_shop_performance_global_level(4,2,3,&global)&&global==99);
 assert(mw_shop_performance_vehicle_price(&p,4,4,2,&global,&quote_cost)==1&&global==2&&quote_cost==5000);
 assert(mw_shop_award_upgrade(&bank,"decals",1,&applied)&&applied&&bank.records[44][0]==1);
 assert(mw_shop_award_upgrade(&bank,"decals",2,&applied)&&applied&&bank.records[46][0]==2);
 assert(mw_shop_award_upgrade(&bank,"decals",3,&applied)&&applied&&bank.records[48][0]==3);
 saved_bank=bank;assert(mw_shop_award_upgrade(&bank,"Engine",2,&applied)&&!applied&&!memcmp(&bank,&saved_bank,sizeof(bank)));
 applied=true;assert(!mw_shop_award_upgrade(&bank,NULL,2,&applied)&&applied&&!memcmp(&bank,&saved_bank,sizeof(bank)));
 MwShopPrices saved=p;raw[159]^=1;assert(!mw_shop_prices_open(&p,raw,sizeof(raw))&&!memcmp(&p,&saved,sizeof(p)));raw[159]^=1;
 u32(raw+144,4);u32(raw+148,1);seal(raw,sizeof(raw));assert(!mw_shop_prices_open(&p,raw,sizeof(raw)));
 u32(raw+144,8);u32(raw+148,2);u32(raw+156,0x7fc00000);seal(raw,sizeof(raw));assert(!mw_shop_prices_open(&p,raw,sizeof(raw)));
 return 0;
}
