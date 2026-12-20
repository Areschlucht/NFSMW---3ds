#include "mw_feng_text.h"
#include <math.h>
#include <stdint.h>
#include <string.h>
static float f32(float value){volatile float result=value;return result;}
static bool newline(uint16_t c){return c==10||c==94;}
static uint16_t convert(uint16_t c)
{
    if(c>=0xff80)c&=255;
    if(c==0x99)return 0x2122;
    if(c==0x9c)return 0x153;
    if(c==0xa0)return 32;
    return c;
}
static uint16_t character(const MwFengTextRequest *r,size_t at)
{return at<r->length?r->text[at]:0;}
static float width(const MwFengFont *font,uint16_t c,uint16_t previous,uint32_t flags)
{
    if(c==13||(!(flags&0x20)&&newline(c)))return 0;
    c=convert(c);MwFengFontGlyph glyph;
    if(!mw_feng_font_glyph(font,c,&glyph))return 0;
    int32_t kern=0;
    if(previous&&!mw_feng_font_kerning(font,c,previous,&kern))return 0;
    return f32((float)kern+(float)glyph.advance_x);
}
static float line_width(const MwFengFont *font,const MwFengTextRequest *r,size_t start)
{
    float result=0,last_space=0;bool wrap=(r->format&16)!=0;
    for(size_t at=start;at<r->length;at++){
        uint16_t c=r->text[at];if(newline(c))break;
        if(c==32)last_space=result;
        /* Original8016ED58/60 passes extsh(address), not *previous_char. */
        uint16_t previous=at==start?0:(uint16_t)(r->source_string_address_low16+at*2);
        result=f32(result+width(font,c,previous,r->object_flags));
        if(r->max_width&&(float)r->max_width<result&&wrap){if(last_space>0)result=last_space;break;}
    }return result;
}
static float word_width(const MwFengFont *font,const MwFengTextRequest *r,size_t start)
{
    if(r->object_flags&0x200)return 0;
    float result=0;
    for(size_t at=start;at<r->length;at++){
        uint16_t previous=at?r->text[at-1]:0;
        result=f32(result+width(font,r->text[at],previous,r->object_flags));
        uint16_t next=character(r,at+1);if(!next||next==32||newline(next))break;
    }return result;
}
static float text_height(const MwFengFont *font,const MwFengFontInfo *info,const MwFengTextRequest *r,int32_t leading)
{
    float height=0,current=0;bool last=true,wrap=(r->format&16)!=0;
    for(size_t at=0;at<r->length;at++){
        uint16_t c=r->text[at];bool next_line=newline(c);
        if(!next_line&&c!=13){
            MwFengFontGlyph glyph;if(mw_feng_font_glyph(font,(uint16_t)(c&255),&glyph))last=true;
            if(wrap&&r->max_width){
                if(c==32&&(float)r->max_width<f32(current+word_width(font,r,at)))next_line=true;
                current=f32(current+width(font,c,at?r->text[at-1]:0,r->object_flags));
            }
        }
        if(next_line){last=false;current=0;height=f32(f32(height+(float)leading)+(float)info->height);}
    }
    if(last)height=f32(height+(float)info->height);
    return height;
}
static float offset_x(uint32_t format,float width)
{return format&1?f32(width*-.5f):format&2?-width:0;}
static float offset_y(uint32_t format,float height)
{return format&4?f32(height*-.5f):format&8?-height:0;}
static MwFengTextStatus validate(const MwFengFont *font,const MwFengTextRequest *r,
    MwFengFontInfo *info,int32_t *leading)
{
    if(!r||(r->length&&!r->text)||r->length>4096||(r->format&~31u)||
       !mw_feng_font_info(font,info))return MW_FENG_TEXT_INVALID;
    float scaled=f32((float)r->leading*info->leading_scale);
    if(!isfinite(scaled)||scaled< -2147483648.f||scaled>=2147483648.f)return MW_FENG_TEXT_INVALID;
    *leading=(int32_t)scaled;
    for(size_t i=0;i<r->length;i++){
        if(!r->text[i]||(r->text[i]<32&&r->text[i]!=10&&r->text[i]!=13))return MW_FENG_TEXT_INVALID;
        if(r->text[i]=='$'&&!(r->object_flags&0x820))return MW_FENG_TEXT_UNSUPPORTED_MARKUP;
    }
    return MW_FENG_TEXT_OK;
}
MwFengTextStatus mw_feng_text_layout(const MwFengFont *font,const MwFengTextRequest *r,
    MwFengTextEmit emit,void *context,MwFengTextMetrics *out)
{
    if(!out)return MW_FENG_TEXT_INVALID;
    MwFengFontInfo info;int32_t leading;
    MwFengTextStatus status=validate(font,r,&info,&leading);
    if(status!=MW_FENG_TEXT_OK)return status;
    MwFengTextMetrics metrics={.line_count=1};
    metrics.first_line_width=line_width(font,r,0);metrics.text_height=text_height(font,&info,r,leading);
    float x=offset_x(r->format,metrics.first_line_width),y=offset_y(r->format,metrics.text_height),line_start=x;
    bool wrap=(r->format&16)!=0;
    for(size_t at=0;at<r->length;at++){
        uint16_t raw=r->text[at];
        if(raw==32&&x==line_start&&wrap)continue;
        if(!(r->object_flags&0x20)&&newline(raw)){
            if(at+1==r->length)break;
            x=offset_x(r->format,line_width(font,r,at+1));line_start=x;
            y=f32(y+f32((float)info.height+(float)leading));metrics.line_count++;continue;
        }
        if(r->max_width&&raw==32&&wrap&&f32(f32(x-line_start)+word_width(font,r,at))>(float)r->max_width){
            x=offset_x(r->format,line_width(font,r,at+1));line_start=x;
            y=f32(y+f32((float)info.height+(float)leading));metrics.line_count++;continue;
        }
        uint16_t c=convert(raw);MwFengFontGlyph glyph;
        if(!mw_feng_font_glyph(font,c,&glyph)){metrics.missing_glyphs++;continue;}
        int32_t kern=0;if(at&&!mw_feng_font_kerning(font,c,r->text[at-1],&kern))return MW_FENG_TEXT_INVALID;
        float w=glyph.width<4?4.f:(float)glyph.width;
        MwFengTextQuad q={.source_index=(uint32_t)at,.unicode=c,
            .x0=f32(f32(x+(float)kern)+(float)glyph.offset_x),
            .y0=f32(f32(y+(float)glyph.offset_y)+info.baseline_offset),.z=1,
            .u0=f32((float)glyph.u/(float)info.atlas_width),.v0=f32((float)glyph.v/(float)info.atlas_height),
            .u1=f32((float)(glyph.u+glyph.width+1)/(float)info.atlas_width),
            .v1=f32((float)(glyph.v+glyph.height)/(float)info.atlas_height)};
        q.x1=f32(q.x0+w);q.y1=f32(q.y0+(float)glyph.height);
        if(emit&&!emit(context,&q))return MW_FENG_TEXT_CALLBACK_STOPPED;
        metrics.quad_count++;
        /* Original rendering supplies Format, rather than object Flags, to
         * GetCharacterWidth at8016EA20. Keep that distinction. */
        x=f32(x+width(font,c,at?r->text[at-1]:0,r->format));
    }
    metrics.final_x=x;metrics.final_y=y;*out=metrics;return MW_FENG_TEXT_OK;
}
MwFengTextStatus mw_feng_text_scale_x(const MwFengFont *font,const MwFengTextRequest *r,float *out)
{
    if(!out)return MW_FENG_TEXT_INVALID;
    MwFengFontInfo info;int32_t leading;
    MwFengTextStatus status=validate(font,r,&info,&leading);
    if(status!=MW_FENG_TEXT_OK)return status;
    float scale=1;
    if(r->max_width&&!(r->format&16)){
        MwFengTextRequest measure=*r;measure.object_flags=0;measure.max_width=0;measure.format=0;
        float width=line_width(font,&measure,0);
        if(width>(float)r->max_width)scale=f32((float)r->max_width/width);
    }
    if(!isfinite(scale)||scale<0||scale>1)return MW_FENG_TEXT_INVALID;
    *out=scale;return MW_FENG_TEXT_OK;
}
bool mw_feng_text_scale_transform(const float transform[16],float scale_x,float out[16])
{
    if(!transform||!out||!isfinite(scale_x)||scale_x<0||scale_x>1)return false;
    for(unsigned i=0;i<16;i++)if(!isfinite(transform[i]))return false;
    float scale[16]={0},result[16];scale[0]=scale_x;scale[5]=scale[10]=scale[15]=1;
    for(unsigned row=0;row<4;row++)for(unsigned col=0;col<4;col++){
        float value=f32(scale[row*4]*transform[col]);
        value=fmaf(scale[row*4+1],transform[4+col],value);
        value=fmaf(scale[row*4+2],transform[8+col],value);
        result[row*4+col]=fmaf(scale[row*4+3],transform[12+col],value);
        if(!isfinite(result[row*4+col]))return false;
    }
    memcpy(out,result,sizeof result);return true;
}
uint32_t mw_feng_text_literal_flags(uint32_t flags){return flags|0x00400002u;}
uint32_t mw_feng_text_localized_flags(uint32_t flags){return (flags&~2u)|0x00400000u;}
