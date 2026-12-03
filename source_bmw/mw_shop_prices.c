#include "mw_shop_prices.h"
#include <math.h>
#include <string.h>
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char *p){uint32_t u=word(p);float f;memcpy(&f,&u,4);return f;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
bool mw_shop_prices_get(const MwShopPrices *p,uint32_t index,MwShopPrice *out){
 if(!p||!p->data||!out||index>=p->count)return false;
 const unsigned char *r=p->data+128+(size_t)index*16;
 float price=real(r+12);
 if(!isfinite(price)||price<0||price>=2147483648.f)return false;
 *out=(MwShopPrice){word(r),word(r+4),word(r+8),price,(uint32_t)(int32_t)price};return true;
}
bool mw_shop_prices_open(MwShopPrices *out,const void *data,size_t bytes){
 if(!out||!data||bytes<128||bytes>128+512*16)return false;
 const unsigned char *p=data;uint32_t count=word(p+16);
 if(memcmp(p,"NSP1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||
    !count||count>512||word(p+20)!=128||word(p+24)!=16||word(p+28)||bytes!=128+(uint64_t)count*16)return false;
 MwShopPrices view={p,bytes,count};uint32_t entity=0,level=0;
 for(uint32_t i=0;i<count;i++){
  MwShopPrice row;if(!mw_shop_prices_get(&view,i,&row)||!row.entity||row.entity>56||row.level>7||
   (i&&(row.entity<entity||(row.entity==entity&&row.level<=level))))return false;
  entity=row.entity;level=row.level;
 }
 *out=view;return true;
}
uint32_t mw_shop_performance_entity(int32_t type){return type>=0&&type<=6?(uint32_t)type+4:0;}
int mw_shop_price(const MwShopPrices *p,uint32_t entity,int32_t level,uint32_t *cost){
 if(!p||!p->data||!cost)return -1;
 if(!entity||level<0){*cost=0;return 0;}
 uint32_t lo=0,hi=p->count;
 while(lo<hi){uint32_t mid=lo+(hi-lo)/2;MwShopPrice r;if(!mw_shop_prices_get(p,mid,&r))return -1;
  if(r.entity<entity||(r.entity==entity&&r.level<(uint32_t)level))lo=mid+1;else hi=mid;
 }
 if(lo==p->count){*cost=0;return 0;}
 MwShopPrice r;if(!mw_shop_prices_get(p,lo,&r))return -1;
 if(r.entity!=entity||r.level!=(uint32_t)level){*cost=0;return 0;}
 *cost=r.cost;return 1;
}
int mw_shop_performance_price(const MwShopPrices *p,int32_t type,int32_t level,uint32_t *cost){
 return mw_shop_price(p,mw_shop_performance_entity(type),level,cost);
}
bool mw_shop_performance_global_level(int32_t type,int32_t maximum,int32_t requested,int32_t *out){
    if(!out||type<0||type>6)return false;
    int global=(type==1||type==3||type==4)?4:3;
    if(maximum<1||maximum>global||requested<1||requested>maximum)return false;
    *out=global-maximum+requested;return true;
}
int mw_shop_performance_vehicle_price(const MwShopPrices *p,int32_t type,int32_t maximum,int32_t requested,int32_t *global,uint32_t *cost){
    int32_t level;if(!global||!cost||!mw_shop_performance_global_level(type,maximum,requested,&level))return -1;
    uint32_t value;int result=mw_shop_performance_price(p,type,level,&value);
    if(result<0)return result;
    *global=level;*cost=value;return result;
}
bool mw_shop_career_level_unlocked(const MwShopUnlockState *s,int32_t level,bool backroom,bool *out){
 if(!s||!out)return false;
 bool unlocked=s->global_8041eeb0||s->profile_e8_bit14||s->profile_9118||level<=s->actual_unlock_level;
 if(backroom){
  unlocked=unlocked||level<=(int32_t)s->actual_unlock_level+1;
  if((uint8_t)s->actual_unlock_level==s->actual_max_part_level)unlocked=unlocked||level<=7;
 }
 *out=unlocked;return true;
}
void mw_shop_unlock_default(MwShopUnlockBank *bank){
 if(!bank)return;
 memset(bank,0,sizeof(*bank));
 bank->maximum[4]=3;bank->maximum[5]=4;bank->maximum[6]=3;bank->maximum[7]=4;
 bank->maximum[8]=4;bank->maximum[9]=3;bank->maximum[10]=3;bank->maximum[11]=4;
 bank->maximum[12]=5;bank->maximum[13]=6;bank->maximum[14]=6;bank->maximum[15]=6;
 bank->maximum[17]=4;bank->maximum[18]=4;bank->maximum[23]=3;bank->maximum[40]=6;
 bank->initialized=true;
}
bool mw_shop_unlock_apply(MwShopUnlockBank *bank,uint32_t entity,uint32_t filter,int32_t level){
 if(!bank||!bank->initialized||entity>=MW_SHOP_UNLOCK_ENTITIES)return false;
 uint8_t value=(uint8_t)(level<0?0:level),*r=bank->records[entity];
 if(filter&1){r[4]=value;r[5]=value;}
 else if(filter&2){r[5]=value;r[1]=value;r[4]=value;r[0]=value;}
 return true;
}
bool mw_shop_unlock_clear_new(MwShopUnlockBank *bank){
 if(!bank||!bank->initialized)return false;
 for(unsigned i=0;i<MW_SHOP_UNLOCK_ENTITIES;i++){bank->records[i][1]=255;bank->records[i][5]=255;}
 return true;
}
bool mw_shop_award_upgrade(MwShopUnlockBank *bank,const char *type,int32_t level,bool *applied){
 if(!bank||!bank->initialized||!type||!applied)return false;
 static const struct {const char *name;uint32_t entity;} types[]={
  {"brakes",5},{"chassis",6},{"engine",8},{"induction",9},{"nos",10},
  {"tires",4},{"transmission",7},{"bodykit",11},{"decals",50},
  {"hood",14},{"hud",17},{"numbers",43},{"paint",23},{"rims",13},
  {"roofscoop",15},{"spoiler",12},{"tint",18},{"vinyls",40}};
 uint32_t entity=0;
 for(size_t i=0;i<sizeof(types)/sizeof(types[0]);i++)if(!strcmp(type,types[i].name)){entity=types[i].entity;break;}
 if(!entity){*applied=false;return true;}
 if(entity==50){if(level==1)entity=44;else if(level==2)entity=46;else if(level==3)entity=48;}
 if(!mw_shop_unlock_apply(bank,entity,2,level))return false;
 *applied=true;return true;
}
bool mw_shop_career_state(const MwShopUnlockBank *bank,uint32_t entity,bool global,bool bit14,bool flag9118,MwShopUnlockState *out){
 if(!bank||!bank->initialized||entity>=MW_SHOP_UNLOCK_ENTITIES||!out)return false;
 /* Converting via subtraction makes the source extsb independent of the
    implementation's out-of-range unsigned-to-signed conversion policy. */
 unsigned value=bank->records[entity][0];int level=value>=128?(int)value-256:(int)value;
 *out=(MwShopUnlockState){(int8_t)level,bank->maximum[entity],global,bit14,flag9118};return true;
}
