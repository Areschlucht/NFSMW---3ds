#include "mw_memcard_locale.h"
#include <string.h>
enum { TOTAL=5624,INDEX=20,LOCALE=196,COUNT=40,STRINGS=176 };
static uint32_t word(const unsigned char*p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint16_t half(const unsigned char*p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t crc(const unsigned char*p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool range(const void*p,size_t n){return p&&n<=(size_t)(UINTPTR_MAX-(uintptr_t)p);}
static bool overlap(const void*a,size_t na,const void*b,size_t nb){if(!na||!nb)return false;uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;return x<=y?y-x<na:x-y<nb;}
static bool string_span(const MwMemcardLocale*p,uint32_t index,const unsigned char **out,size_t *length){
    if(index>=COUNT||p->bytes!=TOTAL)return false;
    uint32_t start=word(p->data+LOCALE+16+index*4);
    uint32_t end=index+1<COUNT?word(p->data+LOCALE+20+index*4):TOTAL-LOCALE;
    if(start<STRINGS||start>=end||end>TOTAL-LOCALE||start%2||end%2)return false;
    const unsigned char*s=p->data+LOCALE+start;size_t units=(end-start)/2;
    for(size_t i=0;i<units;i++){
        uint16_t c=half(s+i*2);
        if(!c){*out=s;*length=i;return true;}
        if(c>=0xd800&&c<=0xdbff){if(i+1>=units)return false;c=half(s+(i+1)*2);if(c<0xdc00||c>0xdfff)return false;i++;}
        else if(c>=0xdc00&&c<=0xdfff)return false;
    }
    return false;
}
bool mw_memcard_locale_open(MwMemcardLocale*out,const void*data,size_t bytes){
    if(!out||!data||bytes!=TOTAL)return false;
    const unsigned char*p=data;
    if(crc(p,bytes)!=0x6944020au||memcmp(p,"LOCH",4)||word(p+4)!=20||word(p+8)!=1||
       half(p+12)!=1||half(p+14)!=0||word(p+16)!=LOCALE||memcmp(p+INDEX,"LOCI",4)||
       word(p+INDEX+4)!=176||word(p+INDEX+8)!=COUNT||word(p+INDEX+12)||memcmp(p+LOCALE,"LOCL",4)||
       word(p+LOCALE+4)!=TOTAL-LOCALE||word(p+LOCALE+8)||word(p+LOCALE+12)!=COUNT)return false;
    MwMemcardLocale locale={p,bytes};uint16_t previous=0;
    for(uint32_t i=0;i<COUNT;i++){
        uint16_t id=half(p+INDEX+16+i*4),index=half(p+INDEX+18+i*4);const unsigned char*s;size_t n;
        if((i&&id<=previous)||index>=COUNT||!string_span(&locale,index,&s,&n))return false;
        previous=id;
    }
    *out=locale;return true;
}
bool mw_memcard_locale_copy(const MwMemcardLocale*p,uint32_t id,uint16_t*out,size_t capacity,size_t*length){
    if(!p||!p->data||p->bytes!=TOTAL||!id||id>65535||!out||!length||capacity>SIZE_MAX/2||
       !range(out,capacity*2)||!range(length,sizeof(*length))||overlap(out,capacity*2,p->data,p->bytes)||
       overlap(length,sizeof(*length),p->data,p->bytes)||overlap(out,capacity*2,length,sizeof(*length)))return false;
    uint32_t low=0,high=COUNT;
    while(low<high){uint32_t middle=low+(high-low)/2;uint16_t current=half(p->data+INDEX+16+middle*4);if(current<id)low=middle+1;else high=middle;}
    if(low==COUNT||half(p->data+INDEX+16+low*4)!=id)return false;
    const unsigned char*s;size_t units;
    if(!string_span(p,half(p->data+INDEX+18+low*4),&s,&units)||capacity<=units)return false;
    for(size_t i=0;i<=units;i++)out[i]=half(s+i*2);
    *length=units;return true;
}
