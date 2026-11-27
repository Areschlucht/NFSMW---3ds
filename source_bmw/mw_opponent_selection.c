#include "mw_opponent_selection.h"
#include <math.h>
#include <string.h>
static uint32_t word(const unsigned char *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char *p){uint32_t b=word(p);float v;memcpy(&v,&b,4);return v;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool hash(const unsigned char *p,const char *s){for(unsigned i=0;i<32;i++){unsigned a=(unsigned char)s[2*i],b=(unsigned char)s[2*i+1];a=a>='a'?a-'a'+10:a-'0';b=b>='a'?b-'a'+10:b-'0';if(p[i]!=(a*16+b))return false;}return true;}
static const char *model(const MwOpponentPool *p,uint32_t offset){
    if(offset>=p->bytes-p->strings_at)return NULL;
    const unsigned char *s=p->data+p->strings_at+offset;
    for(unsigned i=0;i<64&&offset+i<p->bytes-p->strings_at;i++){
        unsigned c=s[i];if(!c)return i?(const char *)s:NULL;
        if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))return NULL;
    }return NULL;
}
bool mw_opponent_pool_get(const MwOpponentPool *p,unsigned index,MwOpponentCandidate *out){
    if(!p||!p->data||!out||index>=p->count)return false;
    const unsigned char *r=p->data+p->rows_at+index*48;
    MwOpponentCandidate c={.physical_key=word(r),.model_key=word(r+4),.model=model(p,word(r+8)),.random_opponent=word(r+12)!=0};
    for(unsigned i=0;i<3;i++){c.stock[i]=real(r+16+i*4);c.maximum[i]=real(r+28+i*4);}
    *out=c;return true;
}
bool mw_opponent_pool_find(const MwOpponentPool *p,uint32_t key,MwOpponentCandidate *out){
    if(!p||!out)return false;
    for(unsigned i=0;i<p->count;i++){MwOpponentCandidate c;if(!mw_opponent_pool_get(p,i,&c))return false;if(c.physical_key==key){*out=c;return true;}}
    return false;
}
bool mw_opponent_pool_open(MwOpponentPool *out,const void *data,size_t bytes){
    if(!out||!data||bytes<177||bytes>65536)return false;
    const unsigned char *p=data;uint32_t count=word(p+16),strings=128+count*48;
    if(memcmp(p,"NRS1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||
       !count||count>MW_OPPONENT_POOL_MAX||word(p+20)!=128||word(p+24)!=strings||word(p+28)||strings>=bytes||p[strings]||
       !hash(p+32,"5b69c44ffcfc7013a3f24900b33617002b1f68f2484a9108daa5bfe5d72ad20c")||
       !hash(p+64,"33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166"))return false;
    for(unsigned i=96;i<128;i++)if(p[i])return false;
    MwOpponentPool v={p,bytes,count,128,strings};
    for(unsigned i=0;i<count;i++){
        MwOpponentCandidate c;mw_opponent_pool_get(&v,i,&c);
        const unsigned char *r=p+128+i*48;
        if(!c.physical_key||!c.model_key||!c.model||word(r+12)>1||word(r+40)||word(r+44))return false;
        for(unsigned j=0;j<3;j++)if(!isfinite(c.stock[j])||!isfinite(c.maximum[j])||c.stock[j]<0||c.stock[j]>1||c.maximum[j]<0||c.maximum[j]>1)return false;
        for(unsigned j=0;j<i;j++)if(word(p+128+j*48)==c.physical_key)return false;
    }
    *out=v;return true;
}
static uint32_t random_index(uint32_t *seed,uint32_t limit){
    if(!limit)return 0;
    uint32_t old=*seed,x=old^0x1d872b41u,t=x^(x>>5);
    *seed=t^(x^(t<<27));return old%limit;
}
uint32_t mw_opponent_seed_reset(uint32_t raw){(void)random_index(&raw,1);return raw;}
uint32_t mw_opponent_seed_from_ticker(uint32_t ticker){return mw_opponent_seed_reset(ticker+0x12345678u);}
bool mw_opponent_select(const MwOpponentPool *pool,const float performance[3],uint32_t *seed,MwOpponentCandidate selected[2],unsigned *count){
    if(!pool||!pool->data||!pool->count||pool->count>MW_OPPONENT_POOL_MAX||!performance||!seed||!selected||!count)return false;
    float upper[3];
    for(unsigned i=0;i<3;i++){
        if(!isfinite(performance[i]))return false;
        volatile float shifted=performance[i]+0.20000000298023224f;
        upper[i]=shifted<0?0:shifted>1?1:shifted;
    }
    unsigned indices[MW_OPPONENT_POOL_MAX],n=0;
    for(unsigned i=0;i<pool->count;i++){
        MwOpponentCandidate c;if(!mw_opponent_pool_get(pool,i,&c))return false;
        bool admit=c.random_opponent;
        for(unsigned j=0;j<3;j++)if(c.stock[j]>upper[j]||c.maximum[j]<0)admit=false;
        if(admit)indices[n++]=i;
    }
    if(!n)return false;
    uint32_t next=*seed;
    for(unsigned i=0;i<n;i++){unsigned other=random_index(&next,n),tmp=indices[i];indices[i]=indices[other];indices[other]=tmp;}
    unsigned used=n<2?n:2;MwOpponentCandidate result[2];
    for(unsigned i=0;i<used;i++)if(!mw_opponent_pool_get(pool,indices[i],result+i))return false;
    for(unsigned i=0;i<used;i++)selected[i]=result[i];
    *count=used;*seed=next;return true;
}
bool mw_opponent_select_stock_race(const MwOpponentPool *pool,const MwRaceAIPack *pack,uint32_t event,uint32_t player_key,uint32_t *seed,MwRaceAISelection *out){
    if(!seed||!out||!mw_race_ai_event_needs_selection(pack,event))return false;
    MwOpponentCandidate player,selected[2];unsigned count;
    if(!mw_opponent_pool_find(pool,player_key,&player))return false;
    uint32_t next=*seed;
    if(!mw_opponent_select(pool,player.stock,&next,selected,&count))return false;
    MwRaceAISelection result={.event=event};
    for(unsigned i=0;i<MW_RACE_AI_ACTORS;i++){
        MwRaceAISpec source;if(!mw_race_ai_template_spec(pack,event,i,&source))break;
        if(source.random_assignment){
            const MwOpponentCandidate *car=selected+i%count;
            source.model_key=car->model_key;source.physical_key=car->physical_key;
            source.model=car->model;source.preset="";
        }
        result.actors[result.count++]=source;
    }
    if(!result.count)return false;
    *out=result;*seed=next;return true;
}
