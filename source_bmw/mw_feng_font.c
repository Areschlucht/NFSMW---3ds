#include "mw_feng_font.h"
#include <math.h>
#include <string.h>
enum {HEADER=416,GLYPH_BYTES=16,KERN_BYTES=4};
static uint32_t word(const unsigned char *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint16_t half(const unsigned char *p){return p[0]|(uint16_t)p[1]<<8;}
static int32_t signed_word(const unsigned char *p){uint32_t u=word(p);int32_t s;memcpy(&s,&u,4);return s;}
static float number(const unsigned char *p){uint32_t u=word(p);float f;memcpy(&f,&u,4);return f;}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool nonzero(const unsigned char *p){unsigned v=0;for(unsigned i=0;i<32;i++)v|=p[i];return v!=0;}
static bool label(const unsigned char *p,uint32_t expected){
    unsigned n=0;uint32_t hash=~0u;
    for(;n<64&&p[n];n++){unsigned c=p[n];if(c<33||c>126)return false;if(c>='a'&&c<='z')c-=32;hash=hash*33+c;}
    if(!n||n==64||hash!=expected)return false;
    for(;n<64;n++)if(p[n])return false;
    return true;
}
static bool view(const MwFengFont *f){return f&&f->data&&f->bytes>=HEADER;}
bool mw_feng_font_open(MwFengFont *out,const void *bytes,size_t size)
{
    if(!out||!bytes||size<HEADER||size>UINT32_MAX)return false;
    const unsigned char *p=bytes;uint32_t count=word(p+88),glyph_at=word(p+92),kern_count=word(p+96),kern_at=word(p+100);
    if(memcmp(p,"NFF1",4)||word(p+4)!=1||word(p+8)!=size||word(p+12)!=crc(p+16,size-16)||
       !nonzero(p+16)||!nonzero(p+48)||!nonzero(p+384)||!word(p+80)||!word(p+84)||
       !count||count>65536||kern_count>65536||glyph_at!=HEADER||
       kern_at!=HEADER+count*GLYPH_BYTES||size!=(size_t)kern_at+kern_count*KERN_BYTES||
       !word(p+104)||word(p+104)>65536||!word(p+108)||word(p+108)>65536||
       !isfinite(number(p+112))||!isfinite(number(p+116))||number(p+116)<=0||
       !(word(p+124)&0x40000)||signed_word(p+132)<=0||signed_word(p+132)>65535||
       signed_word(p+136)<-128||signed_word(p+136)>127||signed_word(p+140)<-128||signed_word(p+140)>127||
       word(p+144)>255||word(p+148)>255||word(p+152)!=HEADER||word(p+156)||
       !label(p+160,word(p+80))||!label(p+224,word(p+84))||word(p+292)!=word(p+132))return false;
    unsigned next_kern=0;
    for(unsigned i=0;i<count;i++){
        const unsigned char *g=p+glyph_at+i*GLYPH_BYTES;
        if(i&&half(g)<=half(g-GLYPH_BYTES))return false;
        if((uint32_t)half(g+4)+g[2]>word(p+104)||(uint32_t)half(g+6)+g[3]>word(p+108))return false;
        unsigned n=g[11],at=half(g+12);
        if(n){
            if(at!=next_kern||at>kern_count||n>kern_count-at)return false;
            for(unsigned k=0;k<n;k++){
                const unsigned char *r=p+kern_at+(at+k)*KERN_BYTES;
                if(r[3]!=(half(g)&255))return false;
                for(unsigned earlier=0;earlier<k;earlier++)if(half(r)==half(p+kern_at+(at+earlier)*KERN_BYTES))return false;
            }
            next_kern+=n;
        }else if(at)return false;
    }
    if(next_kern!=kern_count)return false;
    *out=(MwFengFont){p,size};return true;
}
bool mw_feng_font_info(const MwFengFont *font,MwFengFontInfo *out)
{
    if(!view(font)||!out)return false;
    const unsigned char *p=font->data;
    *out=(MwFengFontInfo){.name=(const char *)p+160,.texture_name=(const char *)p+224,
        .metrics_archive_sha256=p+16,.metrics_chunk_sha256=p+48,.atlas_archive_sha256=p+384,
        .font_key=word(p+80),.texture_key=word(p+84),.glyph_count=word(p+88),.kern_count=word(p+96),
        .atlas_width=word(p+104),.atlas_height=word(p+108),.source_version=word(p+120),
        .source_flags=word(p+124),.source_size_word=word(p+128),.height=signed_word(p+132),
        .center_x=signed_word(p+136),.center_y=signed_word(p+140),.ascent=word(p+144),.descent=word(p+148),
        .baseline_offset=number(p+112),.leading_scale=number(p+116)};
    return true;
}
bool mw_feng_font_glyph(const MwFengFont *font,uint16_t unicode,MwFengFontGlyph *out)
{
    if(!view(font)||!out)return false;
    const unsigned char *p=font->data;
    unsigned count=word(p+88),at=0;
    while(count){unsigned mid=at+count/2;const unsigned char *g=p+HEADER+mid*GLYPH_BYTES;unsigned code=half(g);
        if(code==unicode){MwFengFontGlyph result={.unicode=(uint16_t)code,.width=g[2],.height=g[3],.u=half(g+4),.v=half(g+6),
            .advance_y=(int8_t)g[8],.offset_x=(int8_t)g[9],.offset_y=(int8_t)g[10],.kern_count=g[11],.kern_index=half(g+12)};
            uint16_t bits=half(g+14);memcpy(&result.advance_x,&bits,2);*out=result;return true;}
        if(code<unicode){at=mid+1;count--;}
        count/=2;
    }return false;
}
bool mw_feng_font_kerning(const MwFengFont *font,uint16_t unicode,uint16_t previous,int32_t *out)
{
    MwFengFontGlyph g;if(!out||!mw_feng_font_glyph(font,unicode,&g))return false;
    const unsigned char *p=font->data;int32_t adjustment=0;
    for(unsigned i=0;i<g.kern_count;i++){
        const unsigned char *r=p+word(p+100)+(g.kern_index+i)*KERN_BYTES;
        if(half(r)==previous){adjustment=(int8_t)r[2];break;}
    }
    *out=adjustment;return true;
}
bool mw_feng_font_state(const MwFengFont *font,unsigned index,uint32_t *out)
{if(!view(font)||!out||index>=24)return false;*out=word(font->data+288+index*4);return true;}
