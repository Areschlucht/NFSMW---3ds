#include "mw_career_series.h"
#include <string.h>
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
bool mw_career_series_open(MwCareerSeriesPack *out,const void *data,size_t bytes){
    if(!out||!data||bytes<128||bytes>131072)return false;
    const unsigned char *p=data;uint32_t count=word(p+16);
    if(memcmp(p,"NCH1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||!count||count>4096||word(p+20)!=8||word(p+24)||word(p+28)||bytes!=128u+(size_t)count*8)return false;
    uint32_t previous=0;
    for(uint32_t i=0;i<count;i++){uint32_t key=word(p+128+i*8);if(!key||(i&&key<=previous))return false;previous=key;}
    *out=(MwCareerSeriesPack){p,bytes,word(p+12),count};return true;
}
bool mw_career_series_next(const MwCareerSeriesPack *p,uint32_t event,uint32_t *target){
    if(!p||!p->data||!target||!event||!p->count||p->count>4096||p->bytes!=128u+(size_t)p->count*8)return false;
    uint32_t lo=0,hi=p->count;
    while(lo<hi){uint32_t mid=lo+(hi-lo)/2;const unsigned char *r=p->data+128+mid*8;uint32_t key=word(r);if(key==event){*target=word(r+4);return true;}if(key<event)lo=mid+1;else hi=mid;}
    return false;
}
bool mw_career_series_done(const MwCareerSeriesPack *p,uint32_t event,bool career,bool abandoned,bool running,MwCareerSeriesTransition *out){
    uint32_t target;if(!out||!mw_career_series_next(p,event,&target))return false;
    MwCareerSeriesTransition s={.count=4,.running_postrace=running};
    s.commands[0]=(MwCareerSeriesCommand){MW_SERIES_SPECIAL_FINALIZATION,event};
    s.commands[1]=(MwCareerSeriesCommand){MW_SERIES_DISABLE_RACE_BARRIERS,0};
    s.commands[2]=(MwCareerSeriesCommand){MW_SERIES_ENABLE_BIN_BARRIERS,0};
    if(abandoned)s.commands[3]=(MwCareerSeriesCommand){MW_SERIES_SET_ROAMING,0};
    else{
        s.running_postrace_written=true;s.running_postrace=career&&target;
        s.commands[3]=(MwCareerSeriesCommand){s.running_postrace?MW_SERIES_RUN_ACTIVITY:MW_SERIES_SET_ROAMING,s.running_postrace?target:0};
    }
    *out=s;return true;
}
