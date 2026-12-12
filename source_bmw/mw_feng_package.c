#include "mw_feng_package.h"
#include <math.h>
#include <string.h>
#define ID(a,b,c,d) ((uint32_t)(a)|(uint32_t)(b)<<8|(uint32_t)(c)<<16|(uint32_t)(d)<<24)
#define TAG(a,b) ((uint16_t)(a)|(uint16_t)(b)<<8)
#define NESTED 0x80000000u
enum { LIMIT_BYTES=64*1024*1024,LIMIT_ITEMS=65536,LIMIT_OBJECTS=4096 };
typedef struct { uint32_t id;MwFengSpan payload; } Chunk;
typedef struct { uint16_t id;MwFengSpan payload; } Tag;
static uint32_t word(const unsigned char *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint16_t half(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static bool chunk_next(MwFengSpan s,size_t *at,Chunk *out){
    if(!s.data||*at>s.bytes||s.bytes-*at<8)return false;
    const unsigned char *p=s.data+*at;uint32_t n=word(p+4);
    if(n>s.bytes-*at-8)return false;
    *out=(Chunk){word(p),{p+8,n}};*at+=8+(size_t)n;return true;
}
static bool tag_next(MwFengSpan s,size_t *at,Tag *out){
    if(!s.data||*at>s.bytes||s.bytes-*at<4)return false;
    const unsigned char *p=s.data+*at;uint16_t n=half(p+2);
    if(n>s.bytes-*at-4)return false;
    *out=(Tag){half(p),{p+4,n}};*at+=4+(size_t)n;return true;
}
static bool chunk_find(MwFengSpan s,uint32_t id,MwFengSpan *out){
    size_t at=0;unsigned count=0,found=0;MwFengSpan result={0};Chunk c;
    while(at<s.bytes){if(++count>LIMIT_ITEMS||!chunk_next(s,&at,&c))return false;if(c.id==id){result=c.payload;found++;}}
    if(found!=1)return false;
    *out=result;return true;
}
static bool ascii_string(MwFengSpan s,size_t at,const char **out){
    if(!s.data||at>=s.bytes)return false;
    for(size_t i=at;i<s.bytes;i++){if(s.data[i]>127)return false;if(!s.data[i]){*out=(const char*)s.data+at;return true;}}
    return false;
}
static bool finite_words(MwFengSpan s,size_t from,size_t to){
    if(to>s.bytes||from>to||(to-from)%4)return false;
    for(size_t at=from;at<to;at+=4){uint32_t w=word(s.data+at);float x;memcpy(&x,&w,4);if(!isfinite(x))return false;}
    return true;
}
static bool type_size(const MwFengPackage *p,uint32_t type,uint32_t *size){
    if(!p->types.data||p->types.bytes%8)return false;
    for(size_t at=0;at<p->types.bytes;at+=8)if(word(p->types.data+at)==type){*size=word(p->types.data+at+4);return true;}
    return false;
}
static bool object_read(MwFengSpan payload,MwFengObject *out){
    MwFengObject o={.chunk=payload};if(!chunk_find(payload,ID('O','b','j','D'),&o.tags))return false;
    Tag t;size_t at=0;uint32_t required=0;unsigned count=0;
    while(at<o.tags.bytes){
        if(++count>LIMIT_ITEMS||!tag_next(o.tags,&at,&t))return false;
        uint32_t value=t.payload.bytes==4?word(t.payload.data):0;
        switch(t.id){
        case TAG('O','t'):if(t.payload.bytes!=4||required&1)return false;o.type=value;required|=1;break;
        case TAG('O','P'):
            if(t.payload.bytes!=16||required&2)return false;
            o.guid=word(t.payload.data);o.name_hash=word(t.payload.data+4);o.flags=word(t.payload.data+8);o.resource_index=word(t.payload.data+12);required|=2;break;
        case TAG('P','A'):if(t.payload.bytes!=4||o.has_parent)return false;o.has_parent=true;o.parent_guid=value;break;
        case TAG('S','A'):
            if(t.payload.bytes<68||t.payload.bytes%4||required&4||!finite_words(t.payload,16,68))return false;
            o.static_data=t.payload;required|=4;break;
        case TAG('O','n'):case TAG('S','L'):{const char *unused;if(!ascii_string(t.payload,0,&unused))return false;break;}
        case TAG('S','t'):
            if(t.payload.bytes<2||t.payload.bytes%2||half(t.payload.data+t.payload.bytes-2))return false;
            /* Validate UTF-16 surrogate pairing, retaining original bytes. */
            for(size_t i=0;i+2<t.payload.bytes;i+=2){uint16_t c=half(t.payload.data+i);if(c>=0xd800&&c<=0xdbff){if(i+4>t.payload.bytes)return false;uint16_t next=half(t.payload.data+i+2);if(next<0xdc00||next>0xdfff)return false;i+=2;}else if(c>=0xdc00&&c<=0xdfff)return false;}
            break;
        case TAG('O','h'):case TAG('I','f'):case TAG('S','b'):case TAG('S','j'):case TAG('S','l'):case TAG('S','w'):case TAG('S','H'):
        case TAG('M','1'):case TAG('M','2'):case TAG('M','3'):case TAG('M','a'):case TAG('M','b'):case TAG('M','c'):
            if(t.payload.bytes!=4)return false;
            break;
        default:return false;
        }
    }
    if(required!=7)return false;
    if((o.type==1||o.type==9||o.type==10||o.type==12)&&o.static_data.bytes>=84&&!finite_words(o.static_data,68,84))return false;
    at=0;Chunk c;count=0;
    while(at<payload.bytes){if(++count>LIMIT_ITEMS||!chunk_next(payload,&at,&c))return false;if(c.id==ID('S','c','r','p'))o.script_count++;}
    *out=o;return true;
}
bool mw_feng_object_tag(const MwFengObject *o,const char name[2],MwFengSpan *out){
    if(!o||!name||!out)return false;
    size_t at=0;Tag t;unsigned count=0;uint16_t id=TAG((unsigned char)name[0],(unsigned char)name[1]);
    while(at<o->tags.bytes){if(++count>LIMIT_ITEMS||!tag_next(o->tags,&at,&t))return false;if(t.id==id){*out=t.payload;return true;}}
    return false;
}
bool mw_feng_resource(const MwFengPackage *p,uint32_t index,MwFengResource *out){
    if(!p||!out||index>=p->resource_count||!p->requests.data||p->requests.bytes<4||p->resource_count>(p->requests.bytes-4)/24)return false;
    const unsigned char *r=p->requests.data+4+(size_t)index*24;MwFengResource result={word(r),word(r+8),word(r+12),word(r+16),word(r+20),NULL};
    if(!ascii_string(p->names,word(r+4),&result.filename))return false;
    *out=result;return true;
}
bool mw_feng_object(const MwFengPackage *p,uint32_t index,MwFengObject *out){
    if(!p||!out||index>=p->object_count)return false;
    size_t at=0;Chunk c;unsigned count=0;
    while(at<p->objects.bytes){if(++count>LIMIT_ITEMS||!chunk_next(p->objects,&at,&c))return false;if(c.id==(ID('F','O','b','j')|NESTED)){if(!index)return object_read(c.payload,out);index--;}}
    return false;
}
static bool script_read(MwFengSpan tags,size_t object_bytes,MwFengScriptView *out){
    size_t at=0;Tag t;MwFengScriptView s={.tags=tags,.object_data_bytes=object_bytes};unsigned count=0;bool header=false;
    while(at<tags.bytes){
        if(++count>LIMIT_ITEMS||!tag_next(tags,&at,&t))return false;
        if(t.id==TAG('S','h')){if(header||t.payload.bytes!=16)return false;s.id=word(t.payload.data);s.length_time_units=(int32_t)word(t.payload.data+4);s.flags=word(t.payload.data+8);s.track_count=word(t.payload.data+12);if(s.length_time_units<0||s.track_count>LIMIT_ITEMS)return false;header=true;}
        else if(!header)return false;
        else if(t.id==TAG('S','c')){if(t.payload.bytes!=4||s.has_chain)return false;s.chain_to_id=word(t.payload.data);s.has_chain=true;}
        else if(t.id==TAG('E','V')){if(t.payload.bytes%12)return false;}
        else if(t.id!=TAG('F','I')&&t.id!=TAG('T','o')&&t.id!=TAG('K','d'))return false;
    }
    if(!header)return false;
    *out=s;return true;
}
bool mw_feng_object_script(const MwFengObject *o,uint32_t index,MwFengScriptView *out){
    if(!o||!out||index>=o->script_count)return false;
    size_t at=0;Chunk c;unsigned count=0;
    while(at<o->chunk.bytes){if(++count>LIMIT_ITEMS||!chunk_next(o->chunk,&at,&c))return false;if(c.id==ID('S','c','r','p')){if(!index)return script_read(c.payload,o->static_data.bytes,out);index--;}}
    return false;
}
static bool track_valid(const MwFengTrackView *t,size_t object_bytes){
    if(!t->parameter_size||t->parameter_size>16||t->parameter_size%4||t->length_time_units<0||
       t->offset_bytes>object_bytes||t->parameter_size>object_bytes-t->offset_bytes||!t->keys.data||!t->key_count||t->key_count>LIMIT_ITEMS)return false;
    size_t stride=4+t->parameter_size;if(t->keys.bytes!=(size_t)t->key_count*stride)return false;
    static const unsigned sizes[]={4,4,4,8,12,16,16};
    if(t->parameter_type<7&&t->parameter_size==sizes[t->parameter_type]&&t->parameter_type>=2&&t->parameter_type<=5)
        for(size_t at=0;at<t->keys.bytes;at+=stride)if(!finite_words((MwFengSpan){t->keys.data+at,stride},4,stride))return false;
    return true;
}
bool mw_feng_script_track(const MwFengScriptView *s,uint32_t index,MwFengTrackView *out){
    if(!s||!out||index>=s->track_count)return false;
    size_t at=0;Tag t;MwFengTrackView track={0},result={0};uint32_t count=0,running=0;bool have=false,found=false;
    while(at<s->tags.bytes){
        if(!tag_next(s->tags,&at,&t))return false;
        if(t.id==TAG('F','I')){
            if(have){if(!track_valid(&track,s->object_data_bytes))return false;if(count-1==index){result=track;found=true;}}
            if(t.payload.bytes!=8||count>=s->track_count)return false;
            track=(MwFengTrackView){.offset_bytes=running,.parameter_type=t.payload.data[0],.parameter_size=t.payload.data[1],.interpolation=t.payload.data[2],.action=t.payload.data[3],.length_time_units=(int32_t)word(t.payload.data+4)};
            if(!track.parameter_size||track.parameter_size>16||track.parameter_size%4)return false;
            running+=track.parameter_size;count++;have=true;
        }else if(t.id==TAG('T','o')){if(!have||t.payload.bytes!=4)return false;track.offset_bytes=(uint32_t)t.payload.data[0]*4;}
        else if(t.id==TAG('K','d')){
            if(!have||track.keys.data||!t.payload.bytes||t.payload.bytes%(4+track.parameter_size))return false;
            track.keys=t.payload;track.key_count=(uint32_t)(t.payload.bytes/(4+track.parameter_size));
        }
    }
    if(have){if(!track_valid(&track,s->object_data_bytes))return false;if(count-1==index){result=track;found=true;}}
    if(count!=s->track_count||!found)return false;
    *out=result;return true;
}
bool mw_feng_track_key(const MwFengTrackView *t,uint32_t index,int32_t *stamp,uint32_t words[4]){
    if(!t||!stamp||!words||index>=t->key_count||!t->keys.data||!t->parameter_size||t->parameter_size>16||t->parameter_size%4)return false;
    size_t stride=4+t->parameter_size;if(t->key_count>t->keys.bytes/stride)return false;
    const unsigned char *p=t->keys.data+(size_t)index*stride;uint32_t result[4]={0};for(unsigned i=0;i<t->parameter_size/4;i++)result[i]=word(p+4+i*4);
    int32_t time=(int32_t)word(p);memcpy(words,result,sizeof result);*stamp=time;return true;
}
bool mw_feng_package_open(MwFengPackage *out,const void *data,size_t bytes){
    if(!out||!data||bytes<8||bytes>LIMIT_BYTES)return false;
    MwFengPackage p={.source={data,bytes}};size_t at=0;Chunk root;
    if(!chunk_next(p.source,&at,&root)||at!=bytes||root.id!=(ID('F','E','n','g')|NESTED))return false;
    MwFengSpan head,res;
    if(!chunk_find(root.payload,ID('P','k','H','d'),&head)||head.bytes<24||word(head.data)!=0x20000||
       !chunk_find(root.payload,ID('T','y','p','S'),&p.types)||!p.types.bytes||p.types.bytes%8||p.types.bytes/8>LIMIT_ITEMS||
       !chunk_find(root.payload,ID('R','e','s','L')|NESTED,&res)||
       !chunk_find(root.payload,ID('O','b','j','L')|NESTED,&p.objects))return false;
    p.flags=word(head.data+4);p.resource_count=word(head.data+8);p.root_count=word(head.data+12);
    uint32_t n=word(head.data+16),path=word(head.data+20);
    if(!n||!path||n>head.bytes-24||path>head.bytes-24-n||
       !ascii_string((MwFengSpan){head.data+24,n},0,&p.name)||!ascii_string((MwFengSpan){head.data+24+n,path},0,&p.filename))return false;
    for(size_t i=0;i<p.types.bytes;i+=8){uint32_t kind=word(p.types.data+i),size=word(p.types.data+i+4);if(size<68||size>4096)return false;for(size_t j=0;j<i;j+=8)if(word(p.types.data+j)==kind)return false;}
    if(!chunk_find(res,ID('R','s','N','m'),&p.names)||!chunk_find(res,ID('R','s','R','q'),&p.requests)||
       p.requests.bytes<4||p.resource_count>LIMIT_ITEMS||word(p.requests.data)!=p.resource_count||p.requests.bytes!=4+(size_t)p.resource_count*24)return false;
    for(uint32_t i=0;i<p.resource_count;i++){MwFengResource r;if(!mw_feng_resource(&p,i,&r))return false;}
    MwFengSpan button;if(!chunk_find(p.objects,ID('B','u','t','n'),&button)||button.bytes!=4)return false;p.button_count=word(button.data);
    at=0;Chunk c;uint32_t roots=0;unsigned chunk_count=0;
    while(at<p.objects.bytes){
        if(++chunk_count>LIMIT_ITEMS||!chunk_next(p.objects,&at,&c))return false;
        if(c.id==ID('B','u','t','n'))continue;
        if(c.id!=(ID('F','O','b','j')|NESTED)||p.object_count>=LIMIT_OBJECTS)return false;
        MwFengObject o;uint32_t size;if(!object_read(c.payload,&o)||!type_size(&p,o.type,&size)||o.static_data.bytes!=size||(o.resource_index!=0xffff&&o.resource_index>=p.resource_count))return false;
        bool parent_ok=!o.has_parent;
        for(uint32_t j=0;j<p.object_count;j++){
            MwFengObject prior;if(!mw_feng_object(&p,j,&prior)||prior.guid==o.guid)return false;
            if(o.has_parent&&prior.guid==o.parent_guid){if(prior.type!=5)return false;parent_ok=true;}
        }
        if(!parent_ok)return false;
        if(!o.has_parent)roots++;
        for(uint32_t j=0;j<o.script_count;j++){
            MwFengScriptView s;if(!mw_feng_object_script(&o,j,&s))return false;
            /* Even zero-track scripts must have no stray FI/To/Kd. */
            if(!s.track_count){size_t cursor=0;Tag t;while(cursor<s.tags.bytes){if(!tag_next(s.tags,&cursor,&t))return false;if(t.id==TAG('F','I')||t.id==TAG('T','o')||t.id==TAG('K','d'))return false;}}
            for(uint32_t k=0;k<s.track_count;k++){MwFengTrackView t;if(!mw_feng_script_track(&s,k,&t))return false;}
        }
        p.object_count++;
    }
    if(roots!=p.root_count)return false;
    at=0;while(at<root.payload.bytes){if(!chunk_next(root.payload,&at,&c))return false;if(c.id!=ID('P','k','H','d')&&c.id!=ID('T','y','p','S')&&c.id!=(ID('R','e','s','L')|NESTED)&&c.id!=(ID('O','b','j','L')|NESTED))p.opaque_root_chunks++;}
    *out=p;return true;
}
