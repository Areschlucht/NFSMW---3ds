#include "mw_feng_language.h"
#include <string.h>
static uint32_t word(const unsigned char *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint16_t half(const unsigned char *p){return p[0]|(uint16_t)p[1]<<8;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
bool mw_feng_language_open(MwFengLanguage *out,const void *data,size_t bytes){
    if(!out||!data||bytes<64||bytes>4*1024*1024)return false;
    const unsigned char *p=data;uint32_t count=word(p+16),at=word(p+28);
    if(memcmp(p,"NLL1",4)||word(p+4)!=1||word(p+8)!=bytes||word(p+12)!=crc(p+16,bytes-16)||
       !count||count>100000||word(p+20)!=64||word(p+24)!=12||at!=64+count*12||at>bytes)return false;
    const char *sha="fda4935491869ddaa3eba335c3425aa9cbc8fcbd82a58a20f7334ecbbbd8fa4a";
    for(unsigned i=0;i<32;i++){unsigned a=sha[i*2],b=sha[i*2+1];a=a>='a'?a-'a'+10:a-'0';b=b>='a'?b-'a'+10:b-'0';if(p[32+i]!=a*16+b)return false;}
    uint32_t previous=0;
    for(uint32_t i=0;i<count;i++){
        const unsigned char *r=p+64+i*12;uint32_t key=word(r),offset=word(r+4),length=word(r+8);
        if((i&&key<=previous)||offset!=at||length>32768||length+1>(bytes-at)/2)return false;
        for(uint32_t j=0;j<length;j++)if(!half(p+at+j*2))return false;
        if(half(p+at+length*2))return false;
        at+=(length+1)*2;previous=key;
    }
    if(at!=bytes)return false;
    *out=(MwFengLanguage){p,bytes};return true;
}
bool mw_feng_language_copy(const MwFengLanguage *pack,uint32_t key,uint16_t *out,size_t capacity,size_t *length){
    if(!pack||!pack->data||pack->bytes<64||!out||!length)return false;
    const unsigned char *p=pack->data;uint32_t low=0,high=word(p+16);
    while(low<high){uint32_t mid=low+(high-low)/2;const unsigned char *r=p+64+mid*12;uint32_t k=word(r);
        if(k<key)low=mid+1;else if(k>key)high=mid;else{
            uint32_t n=word(r+8),offset=word(r+4);if(capacity<(size_t)n+1)return false;
            for(uint32_t i=0;i<=n;i++)out[i]=half(p+offset+i*2);
            *length=n;return true;
        }
    }return false;
}
