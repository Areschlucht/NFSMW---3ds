#include "mw_career_rivals.h"
#include <string.h>
static uint32_t w(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
bool mw_career_rivals_get(const MwCareerRivalsPack *p,unsigned bin,MwCareerRival *out){
    if(!p||!p->data||p->bytes<1268||!out||bin<1||bin>15)return false;
    const unsigned char *r=p->data+128+(bin-1)*76;MwCareerRival s={0};
    s.bin=w(r);s.bin_key=w(r+4);s.sms_id=w(r+8);
    if(s.bin!=bin||!s.bin_key||(s.sms_id>149&&s.sms_id!=UINT32_MAX))return false;
    uint32_t start=w(p->data+24),pool=w(p->data+28);
    if(start!=1268||p->bytes<start||pool!=p->bytes-start)return false;
    for(unsigned i=0;i<8;i++){
        uint32_t at=w(r+44+i*4);if(at>=pool||(at&&p->data[start+at-1]))return false;
        const unsigned char *text=p->data+start+at;size_t remain=pool-at;
        const unsigned char *end=memchr(text,0,remain<4096?remain:4096);if(!end||(i<5&&end==text))return false;
        s.language_keys[i]=w(r+12+i*4);s.text[i]=(const char *)text;
    }
    *out=s;return true;
}
bool mw_career_rivals_open(MwCareerRivalsPack *out,const void *data,size_t bytes){
    if(!out||!data||bytes<1268||bytes>131072)return false;
    const unsigned char *p=data;
    if(memcmp(p,"NCB1",4)||w(p+4)!=1||w(p+8)!=bytes||w(p+12)!=crc(p+16,bytes-16)||w(p+16)!=15||w(p+20)!=76)return false;
    MwCareerRivalsPack s={p,bytes,w(p+12)};MwCareerRival r;
    for(unsigned i=1;i<=15;i++)if(!mw_career_rivals_get(&s,i,&r))return false;
    *out=s;return true;
}
static char glyph(unsigned char c){if(c==0x82||c==0x83||c==0x91||c==0x92)return '\'';return c>=32&&c<127?(char)c:' ';}
bool mw_career_rivals_text_page(const char *text,unsigned page,char lines[6][40],bool *last){
    if(!text||!last||!lines||page>128)return false;
    size_t n=0;while(n<4096&&text[n])n++;if(n==4096)return false;
    memset(lines,0,6*40);unsigned row=0;size_t at=0;unsigned first=page*6;
    do{
        char line[40]={0};unsigned used=0;
        while(at<n&&text[at]==' ')at++;
        while(at<n&&used<38&&text[at]!='^'&&text[at]!='\n')line[used++]=glyph((unsigned char)text[at++]);
        if(used==38&&at<n&&text[at]!=' '&&text[at]!='^'&&text[at]!='\n'){
            unsigned split=used;while(split&&line[split-1]!=' ')split--;
            if(split){at-=used-split;used=split;}
        }
        while(used&&line[used-1]==' ')used--;
        line[used]=0;
        if(at<n&&(text[at]=='^'||text[at]=='\n'))at++;
        if(row>=first&&row<first+6)memcpy(lines[row-first],line,sizeof(line));
        row++;
        if(row==first+6){*last=at==n;return true;}
    }while(at<n);
    if(row<=first)return false;
    *last=true;return true;
}
