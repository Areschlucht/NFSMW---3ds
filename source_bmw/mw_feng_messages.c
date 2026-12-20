#include "mw_feng_messages.h"
#include <string.h>
#define ID(a,b,c,d) ((uint32_t)(a)|(uint32_t)(b)<<8|(uint32_t)(c)<<16|(uint32_t)(d)<<24)
#define TAG(a,b) ((uint16_t)(a)|(uint16_t)(b)<<8)
enum { LIMIT_BYTES=64*1024*1024,LIMIT_ITEMS=65536,LIMIT_DEPTH=64 };
typedef struct { uint16_t id; MwFengSpan payload; } Tag;
static uint32_t word(const unsigned char *p)
{ return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static uint16_t half(const unsigned char *p)
{ return (uint16_t)(p[0]|(uint16_t)p[1]<<8); }
static bool span_valid(MwFengSpan s)
{ return s.bytes<=LIMIT_BYTES&&(s.data||!s.bytes); }
static bool tag_next(MwFengSpan s,size_t *at,Tag *out)
{
    if(!span_valid(s)||*at>s.bytes||s.bytes-*at<4)return false;
    const unsigned char *p=s.data+*at;uint16_t n=half(p+2);
    if(n>s.bytes-*at-4)return false;
    *out=(Tag){half(p),{p+4,n}};*at+=4+(size_t)n;return true;
}
static bool child(MwFengSpan s,uint32_t id,MwFengSpan *out)
{
    if(!span_valid(s))return false;
    size_t at=0;uint32_t count=0,found=0;MwFengSpan result={0};
    while(at<s.bytes){
        if(++count>LIMIT_ITEMS||s.bytes-at<8)return false;
        const unsigned char *p=s.data+at;uint32_t size=word(p+4);
        if(size>s.bytes-at-8)return false;
        if(word(p)==id){if(++found>1)return false;result=(MwFengSpan){p+8,size};}
        at+=8+(size_t)size;
    }
    *out=result;return true;
}
static bool root_children(const MwFengPackage *p,MwFengSpan *out)
{
    if(!p||!span_valid(p->source)||p->source.bytes<8||
       word(p->source.data)!=(ID('F','E','n','g')|0x80000000u)||
       word(p->source.data+4)!=p->source.bytes-8)return false;
    *out=(MwFengSpan){p->source.data+8,p->source.bytes-8};return true;
}
static bool ascii_string(MwFengSpan s,const char **out,size_t *bytes)
{
    if(!s.data||!s.bytes)return false;
    size_t n=0;while(n<s.bytes&&s.data[n]){if(s.data[n]>127)return false;n++;}
    if(n==s.bytes)return false;
    for(size_t i=n;i<s.bytes;i++)if(s.data[i])return false;
    *out=(const char*)s.data;*bytes=n;return true;
}
static bool string_command(uint32_t id)
{ return id>=512&&id<=516&&id!=515; }
static MwFengCommandKind command_kind(uint32_t id)
{
    if(id==768||id==769||id==1280||id==1281)return MW_FENG_COMMAND_CONDITION;
    if(id==260)return MW_FENG_COMMAND_NOOP; /* Original8018808c, not recovered source. */
    if(id<=3||(id>=256&&id<=259)||(id>=261&&id<=264)||
       (id>=512&&id<=516)||(id>=704&&id<=706))return MW_FENG_COMMAND_ACTION;
    return MW_FENG_COMMAND_UNSUPPORTED;
}
static bool command_next(MwFengSpan tags,size_t *at,MwFengCommand *out)
{
    Tag t;MwFengCommand c={0};unsigned have=0;uint32_t count=0;
    while(*at<tags.bytes){
        size_t before=*at;
        if(++count>LIMIT_ITEMS||!tag_next(tags,at,&t))return false;
        if(t.id==TAG('R','i')){
            if(have){*at=before;break;}
            if(t.payload.bytes!=4)return false;
            c.id=word(t.payload.data);c.kind=command_kind(c.id);have|=1;
        }else if(t.id==TAG('R','u')){
            if(!(have&1)||(have&2)||t.payload.bytes!=4||string_command(c.id))return false;
            c.parameter=word(t.payload.data);have|=2;
        }else if(t.id==TAG('R','s')){
            if(!(have&1)||(have&2)||!string_command(c.id)||
               !ascii_string(t.payload,&c.string_parameter,&c.string_bytes))return false;
            have|=2;
        }else if(t.id==TAG('R','t')){
            if(!(have&1)||(have&4)||t.payload.bytes!=4)return false;
            c.target=word(t.payload.data);have|=4;
        }else if((t.id==TAG('M','i')||t.id==TAG('M','C'))&&!have){
            if(t.payload.bytes!=4)return false;
        }else return false;
    }
    if(have!=7)return false;
    *out=c;return true;
}
static bool conditions_valid(MwFengSpan tags,uint32_t expected)
{
    if(!expected)return true; /* table_open already checked Mi/MC-only grammar. */
    size_t at=0;uint32_t count=0;unsigned depth=0;bool had_else[LIMIT_DEPTH]={false};MwFengCommand c;
    while(at<tags.bytes){
        if(++count>expected||!command_next(tags,&at,&c))return false;
        if(c.id==768||c.id==769){if(depth==LIMIT_DEPTH)return false;had_else[depth++]=false;}
        else if(c.id==1280){if(!depth||had_else[depth-1])return false;had_else[depth-1]=true;}
        else if(c.id==1281){if(!depth)return false;depth--;}
    }
    return count==expected&&!depth;
}
static bool table_open(MwFengSpan tags,MwFengMessageTable *out)
{
    if(!span_valid(tags))return false;
    size_t at=0,start=0;uint32_t responses=0,commands=0,declared=0,read=0,tags_count=0;
    bool have_message=false,have_count=false;Tag t;
    while(at<tags.bytes){
        size_t before=at;
        if(++tags_count>LIMIT_ITEMS||!tag_next(tags,&at,&t))return false;
        if(t.id==TAG('M','i')){
            if(t.payload.bytes!=4)return false;
            if(have_message&&(!have_count||read!=declared||
               !conditions_valid((MwFengSpan){tags.data+start,before-start},declared)))return false;
            start=before;have_message=true;have_count=false;read=0;
            if(++responses>LIMIT_ITEMS)return false;
        }else if(t.id==TAG('M','C')){
            if(!have_message||have_count||t.payload.bytes!=4)return false;
            declared=word(t.payload.data);if(declared>LIMIT_ITEMS)return false;have_count=true;
        }else if(t.id==TAG('R','i')){
            if(!have_count||t.payload.bytes!=4||++read>declared||++commands>LIMIT_ITEMS)return false;
        }else if(t.id==TAG('R','u')||t.id==TAG('R','s')||t.id==TAG('R','t')){
            if(!have_count||!read)return false;
        }else return false;
    }
    if(have_message&&(!have_count||read!=declared||
       !conditions_valid((MwFengSpan){tags.data+start,at-start},declared)))return false;
    *out=(MwFengMessageTable){tags,responses,commands};return true;
}
bool mw_feng_package_messages(const MwFengPackage *p,MwFengMessageTable *out)
{
    if(!out)return false;
    MwFengSpan root,tags;
    if(!root_children(p,&root)||!child(root,ID('P','k','g','R'),&tags))return false;
    MwFengMessageTable result;if(!table_open(tags,&result))return false;*out=result;return true;
}
bool mw_feng_object_messages(const MwFengObject *o,MwFengMessageTable *out)
{
    if(!o||!out)return false;
    MwFengSpan tags;
    if(!child(o->chunk,ID('M','s','g','R'),&tags))return false;
    MwFengMessageTable result;if(!table_open(tags,&result))return false;*out=result;return true;
}
bool mw_feng_response_find(const MwFengMessageTable *table,uint32_t id,MwFengResponse *out)
{
    if(!table||!out)return false;
    MwFengMessageTable valid;
    if(!table_open(table->tags,&valid)||valid.response_count!=table->response_count||valid.command_count!=table->command_count)return false;
    size_t at=0,start=0,end=0;Tag t;uint32_t current=0,count=0;bool found=false;
    while(at<table->tags.bytes){size_t before=at;if(!tag_next(table->tags,&at,&t))return false;
        if(t.id==TAG('M','i')){if(found){end=before;break;}current=word(t.payload.data);start=before;found=current==id;}
        else if(t.id==TAG('M','C')&&found)count=word(t.payload.data);
    }
    if(!found)return false;
    if(!end)end=table->tags.bytes;
    *out=(MwFengResponse){{table->tags.data+start,end-start},id,count};return true;
}
static bool response_valid(const MwFengResponse *r)
{
    if(!r)return false;
    MwFengMessageTable table;
    return table_open(r->tags,&table)&&table.response_count==1&&table.command_count==r->command_count&&
           r->tags.bytes>=8&&word(r->tags.data+4)==r->message_id;
}
bool mw_feng_response_command(const MwFengResponse *r,uint32_t index,MwFengCommand *out)
{
    if(!out||!response_valid(r)||index>=r->command_count)return false;
    size_t at=0;MwFengCommand c;
    for(uint32_t i=0;i<=index;i++)if(!command_next(r->tags,&at,&c))return false;
    *out=c;return true;
}
MwFengMessagesStatus mw_feng_response_visit(const MwFengResponse *r,MwFengCommandVisitor visitor,void *user)
{
    if(!visitor||!response_valid(r))return MW_FENG_MESSAGES_INVALID;
    size_t at=0;MwFengCommand c;
    for(uint32_t i=0;i<r->command_count;i++){
        if(!command_next(r->tags,&at,&c))return MW_FENG_MESSAGES_INVALID;
        if(!visitor(user,&c))return MW_FENG_MESSAGES_STOPPED;
    }
    return MW_FENG_MESSAGES_OK;
}
static bool skip_branch(MwFengSpan tags,size_t *at,uint32_t *index,uint32_t count)
{
    unsigned depth=1;MwFengCommand c;
    while(*index<count){
        if(!command_next(tags,at,&c))return false;
        (*index)++;
        if(c.id==768||c.id==769)depth++;
        else if(c.id==1280&&depth==1)depth=0;
        else if(c.id==1281)depth--;
        if(!depth)return true;
    }
    return false;
}
MwFengMessagesStatus mw_feng_response_dispatch(const MwFengResponse *r,MwFengCurrentScript current,
                                              MwFengCommandVisitor visitor,void *user)
{
    if(!visitor||!response_valid(r))return MW_FENG_MESSAGES_INVALID;
    size_t at=0;uint32_t index=0;MwFengCommand c;
    while(index<r->command_count){
        if(!command_next(r->tags,&at,&c))return MW_FENG_MESSAGES_INVALID;
        index++;
        if(c.id==768||c.id==769){
            uint32_t script;
            if(!current||!current(user,&script))return MW_FENG_MESSAGES_UNSUPPORTED;
            bool matches=script==c.parameter;
            if((c.id==768&&!matches)||(c.id==769&&matches))
                if(!skip_branch(r->tags,&at,&index,r->command_count))return MW_FENG_MESSAGES_INVALID;
        }else if(c.id==1280){if(!skip_branch(r->tags,&at,&index,r->command_count))return MW_FENG_MESSAGES_INVALID;}
        else if(c.id==1281||c.kind==MW_FENG_COMMAND_NOOP)continue;
        else if(c.kind==MW_FENG_COMMAND_UNSUPPORTED)return MW_FENG_MESSAGES_UNSUPPORTED;
        else if(!visitor(user,&c))return MW_FENG_MESSAGES_STOPPED;
    }
    return MW_FENG_MESSAGES_OK;
}
static bool targets_open(MwFengSpan tags,MwFengTargets *out)
{
    if(!span_valid(tags))return false;
    if(!tags.bytes){*out=(MwFengTargets){tags,0};return true;}
    size_t at=0;Tag t;if(!tag_next(tags,&at,&t)||t.id!=TAG('T','c')||t.payload.bytes!=4)return false;
    uint32_t count=word(t.payload.data),read=0;if(count>LIMIT_ITEMS)return false;
    while(at<tags.bytes){
        if(!tag_next(tags,&at,&t)||t.id!=TAG('M','t')||t.payload.bytes<4||t.payload.bytes%4||++read>count)return false;
    }
    if(read!=count)return false;
    *out=(MwFengTargets){tags,count};return true;
}
bool mw_feng_package_targets(const MwFengPackage *p,MwFengTargets *out)
{
    if(!out)return false;
    MwFengSpan root,tags;
    if(!root_children(p,&root)||!child(root,ID('T','a','r','g'),&tags))return false;
    MwFengTargets result;if(!targets_open(tags,&result))return false;*out=result;return true;
}
bool mw_feng_targets_find(const MwFengTargets *targets,uint32_t id,MwFengTargetList *out)
{
    if(!targets||!out)return false;
    MwFengTargets valid;
    if(!targets_open(targets->tags,&valid)||valid.list_count!=targets->list_count)return false;
    size_t at=0;Tag t;
    while(at<targets->tags.bytes){if(!tag_next(targets->tags,&at,&t))return false;
        if(t.id==TAG('M','t')&&word(t.payload.data)==id){
            *out=(MwFengTargetList){{t.payload.data+4,t.payload.bytes-4},id,(uint32_t)(t.payload.bytes/4-1)};return true;
        }
    }return false;
}
bool mw_feng_target_guid(const MwFengTargetList *list,uint32_t index,uint32_t *out)
{
    if(!list||!out||!span_valid(list->guids)||list->count!=list->guids.bytes/4||list->guids.bytes%4||index>=list->count)return false;
    *out=word(list->guids.data+(size_t)index*4);return true;
}
static bool events_valid(const MwFengEvents *events)
{
    if(!events||!span_valid(events->records)||events->length_time_units<0||events->records.bytes%12||
       events->count!=events->records.bytes/12||events->count>LIMIT_ITEMS)return false;
    uint32_t previous=0;
    for(uint32_t i=0;i<events->count;i++){
        uint32_t time=word(events->records.data+(size_t)i*12+8);
        if(i&&time<previous)return false;
        previous=time;
    }return true;
}
bool mw_feng_script_events(const MwFengScriptView *s,MwFengEvents *out)
{
    if(!s||!out||!span_valid(s->tags)||s->length_time_units<0)return false;
    size_t at=0;Tag t;uint32_t count=0,found=0;MwFengSpan records={0};
    while(at<s->tags.bytes){
        if(++count>LIMIT_ITEMS||!tag_next(s->tags,&at,&t))return false;
        if(t.id==TAG('E','V')){if(++found>1||!t.payload.bytes||t.payload.bytes%12)return false;records=t.payload;}
    }
    MwFengEvents result={records,(uint32_t)(records.bytes/12),s->length_time_units};
    if(!events_valid(&result))return false;
    *out=result;return true;
}
bool mw_feng_event(const MwFengEvents *events,uint32_t index,MwFengEvent *out)
{
    if(!out||!events_valid(events)||index>=events->count)return false;
    const unsigned char *r=events->records.data+(size_t)index*12;
    *out=(MwFengEvent){word(r),word(r+4),word(r+8)};return true;
}
MwFengMessagesStatus mw_feng_events_visit(const MwFengEvents *events,int32_t from,int32_t to,
                                         MwFengEventVisitor visitor,void *user)
{
    if(!visitor||!events_valid(events))return MW_FENG_MESSAGES_INVALID;
    if(to<from)return MW_FENG_MESSAGES_OK;
    uint32_t end=(uint32_t)to+(to==events->length_time_units?1u:0u);
    for(uint32_t i=0;i<events->count;i++){
        const unsigned char *r=events->records.data+(size_t)i*12;
        uint32_t time=word(r+8);if(time<(uint32_t)from)continue;if(time>=end)break;
        MwFengEvent value={word(r),word(r+4),time};if(!visitor(user,&value))return MW_FENG_MESSAGES_STOPPED;
    }return MW_FENG_MESSAGES_OK;
}
