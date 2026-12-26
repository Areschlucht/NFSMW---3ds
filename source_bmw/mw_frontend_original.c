#include "rockport_widescreen.h"
#include "mw_frontend_original.h"
#include "mw_feng.h"
#include "mw_feng_player.h"
#include "mw_feng_messages.h"
#include "mw_feng_quad.h"
#include "mw_feng_text.h"
#include "mw_feng_language.h"
#include "mw_memcard_locale.h"
#include "world_vertex.h"
#include <3ds.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { MAX_NODES=512,MAX_RESOURCES=64,MAX_TEXTURES=64,MAX_VERTICES=24000,MAX_MESSAGES=256 };
static char open_error[160];
typedef struct {
    MwFengObject object;MwFengPlayer player;unsigned char *state;int parent;
    uint32_t label_hash,texture_index;uint16_t *text;size_t text_length;
    float render[16],traversal[16],traversal_view[16],depth;int32_t color[4];bool visible;
} Node;
typedef struct {uint32_t key,source_blend,alpha_usage;C3D_Tex texture;MwFengFont font;unsigned char *font_bytes;bool loaded,is_font;} Resource;
typedef struct {uint32_t message,target;int origin;} Message;
typedef struct {unsigned first,count,texture;} Batch;
struct MwFrontendOriginal {
    char directory[384],error[160];unsigned char *package_bytes,*math_bytes,*language_bytes,*card_locale_bytes;
    MwFengPackage package;MwFengMathPack math_pack;MwFengKeyMath math;MwFengLanguage language;MwMemcardLocale card_locale;
    Node *nodes;Resource resources[MAX_RESOURCES];unsigned resource_count,texture_count;
    unsigned char staging[4096];MwFengKey keys[256];MwFengStateScratch scratch;
    Message messages[MAX_MESSAGES];unsigned queued;bool can_continue,input_enabled,failed;
    bool main_menu,profile_manager,alias_list,card_dialog,card_choice_captured,card_has_button,pending_accept,pending_back,action_ready;
    unsigned selection,choice_count,list_first;
    char alias_names[16][32];
    float scrollbar_top,scrollbar_height;
    MwFengScroller scroller;bool scroller_ready;
    uint32_t sound_events[32];unsigned sound_count;
    WorldVertex *vertices;unsigned vertex_count;Batch batches[MAX_VERTICES/6];unsigned batch_count;
    C3D_AttrInfo attributes;C3D_BufInfo buffer;
};
static uint32_t word(const unsigned char*p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static unsigned char *read_bytes(const char *path,size_t *size){
    FILE*f=fopen(path,"rb");if(!f)return NULL;
    if(fseek(f,0,SEEK_END)){fclose(f);return NULL;}long n=ftell(f);
    if(n<=0||n>8*1024*1024||fseek(f,0,SEEK_SET)){fclose(f);return NULL;}
    unsigned char*p=malloc((size_t)n);if(!p){fclose(f);return NULL;}
    bool ok=fread(p,1,(size_t)n,f)==(size_t)n&&!ferror(f);fclose(f);if(!ok){free(p);return NULL;}*size=(size_t)n;return p;
}
static unsigned char *file(MwFrontendOriginal*s,const char *name,size_t *size){char path[512];if(snprintf(path,sizeof path,"%s/%s",s->directory,name)>=(int)sizeof path)return NULL;return read_bytes(path,size);}
static bool fail(MwFrontendOriginal*s,const char *reason,uint32_t detail){snprintf(s->error,sizeof s->error,"%s (%08lx)",reason,(unsigned long)detail);s->failed=true;return false;}
static uint32_t texture_key(const char *name){
    const char *leaf=name,*end=NULL;for(const char*p=name;*p;p++){if(*p=='/'||*p=='\\'){leaf=p+1;end=NULL;}else if(*p=='.')end=p;}
    if(!end)end=leaf+strlen(leaf);
    uint32_t hash=~0u;
    for(const char*p=leaf;p<end;p++){unsigned c=(unsigned char)*p;if(c>='a'&&c<='z')c-=32;hash=hash*33+c;}return hash;
}
static int find_guid(const MwFrontendOriginal*s,uint32_t guid){for(uint32_t i=0;i<s->package.object_count;i++)if(s->nodes[i].object.guid==guid)return (int)i;return -1;}
static int find_hash(const MwFrontendOriginal*s,uint32_t hash){for(uint32_t i=0;i<s->package.object_count;i++)if(s->nodes[i].object.name_hash==hash)return (int)i;return -1;}
static uint32_t slot_hash(unsigned slot){return slot<9?0x4b4e3888u+slot:0xb51549b8u;}
static bool below(const MwFrontendOriginal*s,unsigned index,unsigned ancestor){for(int i=(int)index;i>=0;i=s->nodes[i].parent)if((unsigned)i==ancestor)return true;return false;}
static void visibility_at(MwFrontendOriginal*s,unsigned at,bool show){
    if(show&&(s->nodes[at].player.flags&8))return;
    for(uint32_t i=0;i<s->package.object_count;i++)if(below(s,i,at)){
        bool blocked=false;
        if(show)for(int ancestor=(int)i;ancestor>=0;ancestor=s->nodes[ancestor].parent){
            if(s->nodes[ancestor].player.flags&8){blocked=true;break;}
            if((unsigned)ancestor==at)break;
        }
        if(blocked)continue;
        if(show)s->nodes[i].player.flags&=~1u;else s->nodes[i].player.flags|=1;
        s->nodes[i].player.flags|=0x02400000u;s->nodes[i].object.flags=s->nodes[i].player.flags;
    }
}
static void visibility(MwFrontendOriginal*s,uint32_t hash,bool show){int at=find_hash(s,hash);if(at>=0)visibility_at(s,(unsigned)at,show);}
static bool update_text(MwFrontendOriginal*s,Node*n){
    if(n->object.type!=2)return true;
    MwFengSpan span;size_t length=0;
    if(!(n->object.flags&2)&&mw_feng_language_copy(&s->language,n->label_hash,n->text,1024,&length)){n->text_length=length;return true;}
    if(!mw_feng_object_tag(&n->object,"St",&span)||span.bytes%2||span.bytes>2048)return false;
    for(size_t i=0;i<span.bytes/2;i++){uint16_t c=span.data[i*2]|(uint16_t)span.data[i*2+1]<<8;if(!c){n->text_length=i;n->text[i]=0;return true;}n->text[i]=c;}return false;
}
static bool language_hash(MwFrontendOriginal*s,uint32_t hash,uint32_t label){int at=find_hash(s,hash);if(at<0)return true;for(uint32_t i=0;i<s->package.object_count;i++)if(below(s,i,(unsigned)at)&&s->nodes[i].object.type==2){Node*n=s->nodes+i;n->label_hash=label;n->player.flags=(n->player.flags&~2u)|0x02400000u;n->object.flags=n->player.flags;if(!update_text(s,n))return false;}return true;}
static bool literal_text(MwFrontendOriginal*s,uint32_t hash,const char *text){
    int at=find_hash(s,hash);if(at<0)return true;
    size_t length=strlen(text);if(length>=1024)return false;
    for(size_t c=0;c<length;c++)if((unsigned char)text[c]<32||(unsigned char)text[c]>126)return false;
    for(uint32_t i=0;i<s->package.object_count;i++)if(below(s,i,(unsigned)at)&&s->nodes[i].object.type==2){
        Node*n=s->nodes+i;MwFengSpan capacity;size_t visible=length;
        if(mw_feng_object_tag(&n->object,"Sb",&capacity)&&capacity.bytes==4){uint32_t count=word(capacity.data);if(count&&visible>=count)visible=count-1;}
        for(size_t c=0;c<visible;c++)n->text[c]=(unsigned char)text[c];
        n->text[visible]=0;n->text_length=visible;n->player.flags=mw_feng_text_literal_flags(n->player.flags);n->object.flags=n->player.flags;
    }return true;
}
static bool literal_wide(MwFrontendOriginal*s,uint32_t hash,const uint16_t *text,size_t length){
    if(!text||length>=1024)return false;
    int at=find_hash(s,hash);if(at<0)return true;
    for(uint32_t i=0;i<s->package.object_count;i++)if(below(s,i,(unsigned)at)&&s->nodes[i].object.type==2){
        Node*n=s->nodes+i;memcpy(n->text,text,length*sizeof *text);n->text[length]=0;n->text_length=length;
        n->player.flags=mw_feng_text_literal_flags(n->player.flags);n->object.flags=n->player.flags;
    }return true;
}
static bool image_texture(MwFrontendOriginal*s,unsigned at,uint32_t key){
    Node*n=s->nodes+at;if(n->object.type!=1)return false;
    unsigned index=0;for(;index<s->resource_count;index++)if(s->resources[index].key==key)break;
    if(index==s->resource_count){if(index==MAX_RESOURCES)return fail(s,"Original UI resource budget exceeded",key);s->resources[index].key=key;s->resource_count++;}
    uint32_t previous=n->texture_index<s->resource_count?s->resources[n->texture_index].key:0;
    n->player.flags=mw_feng_image_texture_flags(n->player.flags,previous,key);n->object.flags=n->player.flags;n->texture_index=index;return true;
}
static bool script_hash(MwFrontendOriginal*s,uint32_t hash,uint32_t script){
    int index=find_hash(s,hash);if(index<0)return true;Node*n=s->nodes+index;
    int r=mw_feng_player_select(&n->player,&n->object,script,true,n->state,n->object.static_data.bytes);
    return r==1||r==MW_FENG_STATE_MISSING_SCRIPT;
}
static bool alias_row_script(MwFrontendOriginal*s,unsigned slot,uint32_t script){
    return script_hash(s,0xb2980ba8u+slot,script)&&script_hash(s,0xd9df8590u+slot,script);
}
static float ui_float(float value){volatile float result=value;return result;}
static bool alias_scrollbar(MwFrontendOriginal*s){
    static const uint32_t widgets[]={0x688a1551,0x3fbb7a4e,0x444969fd,0x444969fe};
    bool show=s->choice_count>8;
    for(unsigned i=0;i<4;i++){
        visibility(s,widgets[i],show);
        if(!script_hash(s,widgets[i],show?0x001ca7c0:0x0016a259))return false;
    }
    if(!show)return true;
    int handle=find_hash(s,0x3fbb7a4e);MwFengObjectData data;
    if(handle<0||!mw_feng_state_object_data(s->nodes[handle].state,s->nodes[handle].object.static_data.bytes,&data))return false;
    float size=ui_float(ui_float(8.f/(float)s->choice_count)*s->scrollbar_height);
    float segment=ui_float(ui_float(s->scrollbar_height-size)/fmaxf(1,ui_float((float)s->choice_count-8)));
    data.size[1]=size;
    /* Original SetPosResized computes top with FMADD, then image
     * SetTopLeft computes center with a second FMADD, in this order. */
    data.position[1]=fmaf(size,.5f,fmaf((float)s->list_first,segment,s->scrollbar_top));
    memcpy(s->nodes[handle].state,&data,sizeof data);
    if(!s->selection&&!script_hash(s,0x444969fd,0x00009e99))return false;
    if(s->selection+1==s->choice_count&&!script_hash(s,0x444969fe,0x00009e99))return false;
    return true;
}
static bool bind_alias_rows(MwFrontendOriginal*s){
    for(unsigned row=0;row<8;row++){
        unsigned item=s->list_first+row;bool used=item<s->choice_count;
        visibility(s,0xb2980ba8u+row,used);visibility(s,0xd9df8590u+row,used);
        if(used&&!literal_text(s,0xb2980ba8u+row,s->alias_names[item]))return false;
    }return alias_scrollbar(s);
}
static bool select_alias_row(MwFrontendOriginal*s,unsigned selected){
    if(selected>=s->choice_count)return false;
    if(selected==s->selection)return true;
    unsigned old_slot=s->selection-s->list_first,first=s->list_first;
    if(selected<first)first=selected;else if(selected>=first+8)first=selected-7;
    s->selection=selected;s->list_first=first;
    if(!bind_alias_rows(s))return false;
    unsigned slot=selected-first;
    /* Original paging keeps the same highlighted row's loop running. */
    if(s->can_continue&&slot!=old_slot)return alias_row_script(s,old_slot,0x7ab5521a)&&alias_row_script(s,slot,0x249db7b7);
    return true;
}
static bool enqueue(MwFrontendOriginal*s,uint32_t message,uint32_t target,int origin){if(s->queued>=MAX_MESSAGES)return fail(s,"Original frontend message queue full",message);s->messages[s->queued++]=(Message){message,target,origin};return true;}
static bool sound_event(MwFrontendOriginal*s,uint32_t hash){if(s->sound_count==32)return fail(s,"Original frontend sound queue full",hash);s->sound_events[s->sound_count++]=hash;return true;}
typedef struct {MwFrontendOriginal*s;int object;} Dispatch;
static bool game_message(MwFrontendOriginal*,uint32_t,int);
static bool card_select(MwFrontendOriginal*,unsigned);
static bool current_script(void *context,uint32_t *id){Dispatch*d=context;if(d->object<0)return false;*id=d->s->nodes[d->object].player.script_id;return true;}
static bool command(void *context,const MwFengCommand*c){
    Dispatch*d=context;MwFrontendOriginal*s=d->s;
    if(c->id==0){if(d->object<0)return true;Node*n=s->nodes+d->object;int r=mw_feng_player_select(&n->player,&n->object,c->parameter,true,n->state,n->object.static_data.bytes);return r==1||r==MW_FENG_STATE_MISSING_SCRIPT;}
    if(c->id==1)return enqueue(s,c->parameter,c->target,d->object);
    /* NotifyGame is synchronous: later authored commands may disable input.
     * Queuing it would incorrectly discard a valid button press after that. */
    if(c->id==2)return game_message(s,c->parameter,d->object);
    if(c->id==3){
        if(s->main_menu&&(c->parameter==0x48122792u||c->parameter==0x4ac5e165u)&&!s->scroller.changed)return true;
        return sound_event(s,c->parameter);
    }
    if(c->id==256&&s->card_dialog){
        if(!c->parameter){s->card_has_button=false;return true;}
        int at=find_guid(s,c->parameter);if(at<0)return true;
        for(unsigned i=0;i<s->choice_count;i++)if(s->nodes[at].object.name_hash==0xb8a7c6ccu+i)return card_select(s,i);
        return true;
    }
    if(c->id==257){s->input_enabled=c->parameter==1;return true;}
    return fail(s,"Unbound original frontend controller command",c->id);
}
static bool response(MwFrontendOriginal*s,int index,uint32_t message){
    MwFengMessageTable table;MwFengResponse r;Dispatch d={s,index};
    bool ok=index<0?mw_feng_package_messages(&s->package,&table):mw_feng_object_messages(&s->nodes[index].object,&table);
    if(!ok)return fail(s,"Invalid original response table",message);
    if(!mw_feng_response_find(&table,message,&r))return true;
    return mw_feng_response_dispatch(&r,current_script,command,&d)==MW_FENG_MESSAGES_OK;
}
static bool card_select(MwFrontendOriginal*s,unsigned selected){
    if(selected>=s->choice_count)return true;
    int next=find_hash(s,0xb8a7c6ccu+selected);if(next<0)return false;
    Node*n=s->nodes+next;if(n->object.flags&0x04000001u)return true;
    int previous=find_hash(s,0xb8a7c6ccu+s->selection);
    if(previous>=0&&!enqueue(s,0x55d1e635,s->nodes[previous].object.guid,previous))return false;
    s->selection=selected;s->card_has_button=true;return enqueue(s,0xabc08912,n->object.guid,next);
}
static bool refresh_header(MwFrontendOriginal*s){
    static const uint32_t labels[]={0x5815a2b5,0xcc8cb746,0x54020a7a,0x1afd5be6,0xbcb18f38,0x19a8c0af};
    static const uint32_t profile_labels[]={0x55423473,0x0018ecff,0x001c8ace,0x56b00632};
    if(s->selection>=s->choice_count)return false;
    const uint32_t *names=s->profile_manager?profile_labels:labels;
    if(!language_hash(s,0x5e7b09c9,names[s->selection])||!language_hash(s,0x0dfb7a2e,names[s->selection])||!script_hash(s,0x9c7d33ff,0x0016a259))return false;
    if(!s->selection&&!enqueue(s,0xd7118934,0,-1))return false;
    if(s->selection+1==s->choice_count&&!enqueue(s,0xb9b17747,0,-1))return false;
    return true;
}
static bool focus(MwFrontendOriginal*s,unsigned old,unsigned selected){
    for(unsigned i=0;i<s->choice_count+4;i++){
        int at=find_hash(s,slot_hash(i));if(at<0)return false;Node*n=s->nodes+at;
        if(i==selected+2)n->player.flags&=~0x04000000u;else n->player.flags|=0x04000000u;
        n->object.flags=n->player.flags;
    }
    {int index=find_hash(s,0x4b4e388au+old);if(index>=0&&!enqueue(s,0x55d1e635,s->nodes[index].object.guid,index))return false;}
    int index=find_hash(s,0x4b4e388au+selected);
    return index>=0&&enqueue(s,0xabc08912,s->nodes[index].object.guid,index);
}
static bool game_message(MwFrontendOriginal*s,uint32_t message,int origin){
    if(message==0x35f8620bu){s->can_continue=true;if(s->alias_list&&!alias_row_script(s,s->selection-s->list_first,0x249db7b7))return false;if(s->scroller_ready)s->scroller.delay=false;return true;}
    if(s->card_dialog){
        if(message==0x72619778u||message==0x911c0a4bu){
            if(!s->input_enabled||s->pending_accept)return true;
            unsigned next=s->selection;
            if(message==0x72619778u){if(next)next--;}else if(next+1<s->choice_count)next++;
            return next==s->selection||card_select(s,next);
        }
        if(message==0xc502df5du||message==0x0c407210u){
            int selected=find_hash(s,0xb8a7c6ccu+s->selection);
            if(origin==selected&&s->pending_accept){
                if(message==0xc502df5du)s->card_choice_captured=true;
                else if(s->card_choice_captured)s->action_ready=true;
            }return true;
        }
        if(message==0x84378befu||message==0xe1fde1d1u)return true;
    }
    if(s->alias_list){
        if(message==0x72619778u||message==0x911c0a4bu){
            if(!s->input_enabled||s->pending_accept)return true;
            unsigned next=s->selection;
            if(message==0x72619778u){if(next)next--;}else if(next+1<s->choice_count)next++;
            return select_alias_row(s,next);
        }
        if(message==0x406415e3u){
            if(!s->input_enabled||s->pending_accept)return true;
            s->pending_accept=true;
            /* SD enumeration is already complete and immutable for this
             * page. Deliver the original monitor-complete notification. */
            return enqueue(s,0xeb29392a,0xffffffffu,-1);
        }
        if(message==0xeb29392au){if(s->pending_accept&&!s->pending_back)s->action_ready=true;return true;}
        if(message==0x911ab364u){s->pending_accept=true;s->pending_back=true;s->action_ready=true;return true;}
        if(message==0x84378befu||message==0xe1fde1d1u)return true;
    }
    if(s->main_menu){
        /* Original UIMain/IconScrollerMenu controller notifications. Camera
         * entry is already owned by the surrounding frontend scene. */
        if(message==0x1265ece9u)return true;
        /* FORWARD ends with PAD_ACCEPT after EXITCOMPLETE. The selected
         * option's deferred React already owns the transition; UIMain has
         * no additional PAD_ACCEPT branch. */
        if(message==0x406415e3u||message==0x998e9b00u)return true;
        if(message==0x84378befu)return !s->scroller_ready||mw_feng_scroller_fade(&s->scroller,false);
        if(message==0x9120409eu||message==0xb5971bf1u){
            if(!s->scroller_ready||s->pending_accept||!s->input_enabled)return true;
            unsigned old=s->selection;
            if(!mw_feng_scroller_move(&s->scroller,message==0x9120409eu?-1:1))return true;
            s->selection=s->scroller.selected;return focus(s,old,s->selection)&&refresh_header(s);
        }
        if(message==0x0c407210u){
            int selected=find_hash(s,0x4b4e388au+s->selection);
            if(origin!=selected||s->pending_accept||!s->input_enabled||s->scroller.slots[s->selection+2].grey)return true;
            if(s->profile_manager){s->pending_accept=true;s->action_ready=true;return true;}
            s->pending_accept=true;return enqueue(s,0x587c018bu,0,-1);
        }
        if(message==0x911ab364u&&s->profile_manager){s->pending_back=true;s->pending_accept=true;s->action_ready=true;return true;}
        if(message==0xe1fde1d1u){if(s->pending_accept)s->action_ready=true;return true;}
    }
    return fail(s,"Unbound original game notification",message);
}
static bool dispatch(MwFrontendOriginal*s){
    for(unsigned at=0;at<s->queued;at++){
        Message m=s->messages[at];
        if(m.target==0xffffffffu){if(!game_message(s,m.message,m.origin))return false;continue;}
        if(m.target==0xfffffffbu){if(!sound_event(s,m.message))return false;continue;}
        if(m.target==0||m.target==0xfffffffcu){
            if(!response(s,-1,m.message))return false;
            MwFengTargets targets;MwFengTargetList list;if(!mw_feng_package_targets(&s->package,&targets))return false;
            if(mw_feng_targets_find(&targets,m.message,&list))for(uint32_t i=0;i<list.count;i++){uint32_t guid;if(!mw_feng_target_guid(&list,i,&guid))return false;int n=find_guid(s,guid);if(n>=0&&!response(s,n,m.message))return false;}
        }else {int n=find_guid(s,m.target);if(n<0)return fail(s,"Unbound original message destination",m.target);if(!response(s,n,m.message))return false;}
    }s->queued=0;return true;
}
static bool load_texture(MwFrontendOriginal*s,unsigned index){
    Resource*r=s->resources+index;if(r->loaded)return true;char name[80];size_t bytes;
    snprintf(name,sizeof name,"resources/%08lx.nfr",(unsigned long)r->key);unsigned char *raw=file(s,name,&bytes);MwFengTexture texture;
    if(!raw||!mw_feng_resource_open(&texture,raw,bytes,r->key)){free(raw);return fail(s,"Missing/invalid original UI texture",r->key);}
    if(texture.source_blend>2){free(raw);return fail(s,"Original title blend type unsupported",texture.source_blend);}
    r->source_blend=texture.source_blend;r->alpha_usage=texture.source_alpha_test;
    if(!C3D_TexInit(&r->texture,texture.width,texture.height,GPU_RGBA8)){free(raw);return fail(s,"Original UI texture allocation failed",r->key);}
    memcpy(r->texture.data,texture.pixels,texture.pixel_bytes);C3D_TexFlush(&r->texture);
    C3D_TexSetFilter(&r->texture,GPU_LINEAR,GPU_LINEAR);C3D_TexSetWrap(&r->texture,GPU_REPEAT,GPU_REPEAT);r->loaded=true;s->texture_count++;free(raw);return true;
}
static MwFrontendOriginal *open_package(const char *directory,const char *package_name,bool splash){
    open_error[0]=0;
    if(!directory||strlen(directory)>=384)return NULL;
    MwFrontendOriginal*s=calloc(1,sizeof *s);if(!s)return NULL;snprintf(s->directory,sizeof s->directory,"%s",directory);s->main_menu=!splash;
    char package_path[96];
    if(snprintf(package_path,sizeof package_path,"packages/%s",package_name)>=(int)sizeof package_path)goto bad;
    size_t bytes;s->package_bytes=file(s,package_path,&bytes);
    if(!s->package_bytes||!mw_feng_package_open(&s->package,s->package_bytes,bytes)||s->package.object_count>MAX_NODES||s->package.resource_count>MAX_RESOURCES)goto bad;
    s->math_bytes=file(s,"math.nmt",&bytes);if(!s->math_bytes||!mw_feng_math_open(&s->math_pack,s->math_bytes,bytes)||!mw_feng_math_bind(&s->math_pack,&s->math))goto bad;
    s->language_bytes=file(s,"english.nll",&bytes);if(!s->language_bytes||!mw_feng_language_open(&s->language,s->language_bytes,bytes))goto bad;
    s->nodes=calloc(s->package.object_count,sizeof *s->nodes);s->vertices=linearAlloc(MAX_VERTICES*sizeof *s->vertices);if(!s->nodes||!s->vertices)goto bad;
    s->scratch=(MwFengStateScratch){s->staging,sizeof s->staging,s->keys,256};s->resource_count=s->package.resource_count;
    for(unsigned i=0;i<s->resource_count;i++){
        MwFengResource original;if(!mw_feng_resource(&s->package,i,&original))goto bad;
        Resource*r=s->resources+i;r->key=original.type==7&&!original.handle?0x66994f4au:texture_key(original.filename);r->is_font=original.type==2;
        if(r->is_font){char name[80];snprintf(name,sizeof name,"fonts/%08lx.nff",(unsigned long)r->key);r->font_bytes=file(s,name,&bytes);if(!r->font_bytes||!mw_feng_font_open(&r->font,r->font_bytes,bytes))goto bad;}
    }
    for(uint32_t i=0;i<s->package.object_count;i++){
        Node*n=s->nodes+i;if(!mw_feng_object(&s->package,i,&n->object))goto bad;
        n->texture_index=n->object.resource_index;
        if(n->object.type==1&&n->object.static_data.bytes<sizeof(MwFengImageData))goto bad;
        if(n->object.type==2&&(n->object.resource_index>=s->resource_count||!s->resources[n->object.resource_index].is_font))goto bad;
        n->parent=n->object.has_parent?find_guid(s,n->object.parent_guid):-1;if(n->object.has_parent&&(n->parent<0||n->parent>=(int)i))goto bad;
        n->state=malloc(n->object.static_data.bytes);if(!n->state||mw_feng_player_initialize(&n->player,&n->object,&s->math,n->state,n->object.static_data.bytes,&s->scratch)!=1)goto bad;
        if(n->object.type==2){n->text=calloc(1024,sizeof *n->text);MwFengSpan label;if(!n->text)goto bad;if(mw_feng_object_tag(&n->object,"SH",&label)&&label.bytes==4)n->label_hash=word(label.data);if(!update_text(s,n))goto bad;}
    }
    /* Original PackageWasLoaded updates once at zero before activating the
     * controller, then applies the platform callbacks after activation. */
    if(!mw_frontend_original_step(s,0))goto bad;
    /* Original USA SplashScreen constructor, not replacement presentation. */
    if(splash){
    visibility(s,0x534cc377,false);visibility(s,0x43d41f73,false);visibility(s,0xc4df3ff2,true);
    visibility(s,0x13cf446d,false);visibility(s,0x8c0bd743,false);visibility(s,0x4b98c4b9,false);visibility(s,0x4b98c4b9,true);
    if(!language_hash(s,0x4b98c4b9,0x9ba134fc)||!language_hash(s,0xc4df3ff2,0x9b580a55))goto bad;
    }
    for(uint32_t i=0;i<s->package.object_count;i++)if(s->nodes[i].player.flags&8){
        visibility_at(s,i,false);s->nodes[i].player.flags&=~0x10000000u;s->nodes[i].object.flags=s->nodes[i].player.flags;
    }
    AttrInfo_Init(&s->attributes);AttrInfo_AddLoader(&s->attributes,0,GPU_FLOAT,3);AttrInfo_AddLoader(&s->attributes,1,GPU_FLOAT,2);AttrInfo_AddLoader(&s->attributes,2,GPU_FLOAT,4);
    BufInfo_Init(&s->buffer);BufInfo_Add(&s->buffer,s->vertices,sizeof(WorldVertex),3,0x210);
    return s;
bad:snprintf(open_error,sizeof open_error,"%.48s: %.108s",package_name,mw_frontend_original_error(s));mw_frontend_original_close(s);return NULL;
}
MwFrontendOriginal *mw_frontend_original_open(const char *directory){
    return open_package(directory,"MW_LS_Splash.fng",true);
}
static MwFrontendOriginal *open_scroller(const char *directory,unsigned selected,const char *alias,bool profile){
    unsigned choices=profile?4:6;
    if(selected>=choices||!alias)return NULL;
    if(profile&&!*alias&&selected==2)selected=0;
    MwFrontendOriginal*s=open_package(directory,profile?"MC_ProfileManager.fng":"MainMenu.fng",false);if(!s)return NULL;
    s->profile_manager=profile;s->choice_count=choices;
    static const uint32_t main_icons[]={0x03704f3d,0x9a962438,0x4e6fbb02,0xb0c46023,0x6b303856,0x3058fe37};
    static const uint32_t profile_icons[]={0x43798644,0x2287e063,0x228b7e32,0x0d9035ce};
    const uint32_t *icons=profile?profile_icons:main_icons;
    /* Original ctor hashes its saved master argument (r5), despite the
     * recovered source naming scroll_region here. Read and hide that object. */
    float widths[10],heights[10];int master=find_hash(s,0xb04669e3);MwFengObjectData master_data;
    if(master<0||!mw_feng_state_object_data(s->nodes[master].state,s->nodes[master].object.static_data.bytes,&master_data))goto bad;
    for(unsigned i=0;i<s->choice_count+4;i++){
        int index=find_hash(s,slot_hash(i));MwFengObjectData data;
        if(index<0){fail(s,"Original option slot missing",slot_hash(i));goto bad;}
        if(!mw_feng_state_object_data(s->nodes[index].state,s->nodes[index].object.static_data.bytes,&data)||
           !image_texture(s,(unsigned)index,i<2||i>=choices+2?0x43b6310f:icons[i-2]))goto bad;
        widths[i]=data.size[0];heights[i]=data.size[1];
    }
    if(!mw_feng_scroller_init(&s->scroller,master_data.position[0],master_data.position[1],widths,heights,choices,selected))goto bad;
    s->selection=selected;s->scroller_ready=true;
    if(profile&&!mw_feng_scroller_set_grey(&s->scroller,2,!*alias))goto bad;
    visibility_at(s,(unsigned)master,false);
    if(!profile&&!language_hash(s,0xb71b576d,0xb24aae58))goto bad;
    if(!focus(s,selected,selected)||!refresh_header(s))goto bad;
    /* Native saves do not yet supply original overall/rap-sheet completion
     * statistics. Keep that unbound group hidden instead of displaying authored
     * placeholder percentages as if they were the player's progress. */
    visibility(s,0x8913e195,false);visibility(s,0xfb80cdac,*alias!=0);
    if(!literal_text(s,0xb514e2d8,alias)||!dispatch(s))goto bad;
    return s;
bad:snprintf(open_error,sizeof open_error,"Icon controller: %.140s",mw_frontend_original_error(s));mw_frontend_original_close(s);return NULL;
}
MwFrontendOriginal *mw_frontend_original_open_main(const char *directory,unsigned selected,const char *alias){return open_scroller(directory,selected,alias,false);}
MwFrontendOriginal *mw_frontend_original_open_profiles(const char *directory,unsigned selected,const char *alias){return open_scroller(directory,selected,alias,true);}
MwFrontendOriginal *mw_frontend_original_open_alias_list(const char *directory,const char *const *names,unsigned count,bool deletion){
    if(!names||!count||count>16)return NULL;
    MwFrontendOriginal*s=open_package(directory,"MC_List.fng",false);if(!s)return NULL;
    s->alias_list=true;s->choice_count=count;
    int backing=find_hash(s,0x688a1551);MwFengObjectData backing_data;
    if(backing<0||!mw_feng_state_object_data(s->nodes[backing].state,s->nodes[backing].object.static_data.bytes,&backing_data)||backing_data.size[1]<=0)goto bad;
    s->scrollbar_height=backing_data.size[1];s->scrollbar_top=ui_float(backing_data.position[1]-ui_float(backing_data.size[1]*.5f));
    for(unsigned i=0;i<count;i++){
        if(!names[i]||strlen(names[i])>=sizeof s->alias_names[i])goto bad;
        memcpy(s->alias_names[i],names[i],strlen(names[i])+1);
    }
    if(!language_hash(s,0x426c7b4d,deletion?0xe85326e2:0x841c21af)||!bind_alias_rows(s))goto bad;
    return s;
bad:snprintf(open_error,sizeof open_error,"Alias list: %.140s",mw_frontend_original_error(s));mw_frontend_original_close(s);return NULL;
}
MwFrontendOriginal *mw_frontend_original_open_delete(const char *directory){
    MwFrontendOriginal*s=open_package(directory,"MC_Main_GC.fng",false);if(!s)return NULL;
    s->card_dialog=true;s->choice_count=2;s->selection=0;
    size_t bytes;s->card_locale_bytes=file(s,"card-english.loc",&bytes);
    if(!s->card_locale_bytes||!mw_memcard_locale_open(&s->card_locale,s->card_locale_bytes,bytes))goto bad;
    uint16_t text[1024];size_t length;
    if(!mw_memcard_locale_copy(&s->card_locale,37,text,1024,&length)||!literal_wide(s,0x1e2640fa,text,length))goto bad;
    int body=find_hash(s,0x1e2640fa);if(body<0)goto bad;
    s->nodes[body].player.flags&=~0x200u;s->nodes[body].object.flags=s->nodes[body].player.flags;
    unsigned font=s->nodes[body].object.resource_index;MwFengFontInfo info;
    if(font>=s->resource_count||!mw_feng_font_info(&s->resources[font].font,&info))goto bad;
    float measure=(float)length*(float)info.height;
    if(!enqueue(s,measure<2200?0x79b0c1c7:measure<4400?0xa13adcaf:0x792bc959,0,-1))goto bad;
    for(unsigned i=0;i<3;i++){
        /* Keep these as scalar GUIDs: GCC can bias an indexed table by the
           button GUID induction variable, producing an address whose high
           nibble cannot be represented by a 3DSX absolute relocation. */
        uint32_t label=i==0?0xf9363f30:i==1?0xfb8b67d1:0xfde09072;
        int button=find_hash(s,0xb8a7c6ccu+i);if(button<0)goto bad;
        if(i<2){
            if(!mw_memcard_locale_copy(&s->card_locale,i?9:5,text,1024,&length)||!literal_wide(s,label,text,length))goto bad;
            visibility(s,label,true);visibility_at(s,(unsigned)button,true);
            s->nodes[button].player.flags&=~0x04000000u;
            if(!script_hash(s,0x57689fdd,0xde6eff34))goto bad;
        }else{
            visibility(s,label,false);visibility_at(s,(unsigned)button,false);s->nodes[button].player.flags|=0x04000000u;
        }
        s->nodes[button].object.flags=s->nodes[button].player.flags;
    }
    if(!language_hash(s,0x42adb44c,0x774e4dd9)||!script_hash(s,0x47ff4e7c,0xe18da018))goto bad;
    const uint32_t icons[]={0x0d4f4069,0xfac88427};
    for(unsigned i=0;i<2;i++){int at=find_hash(s,icons[i]);if(at>=0&&!image_texture(s,(unsigned)at,0x6948e2b3))goto bad;}
    if(!card_select(s,0)||!enqueue(s,0xc0f2ae7c,0,-1)||!enqueue(s,0x71fd0f10,0,-1)||!enqueue(s,0x0d9b1c5f,0,-1)||!enqueue(s,0x6d396b10,0,-1)||!dispatch(s))goto bad;
    return s;
bad:snprintf(open_error,sizeof open_error,"Delete dialog: %.140s",mw_frontend_original_error(s));mw_frontend_original_close(s);return NULL;
}
bool mw_frontend_original_back(MwFrontendOriginal*s){
    if(!s||s->failed||(!s->profile_manager&&!s->alias_list)||!s->input_enabled||s->pending_accept)return false;
    return enqueue(s,0x911ab364,0,-1)&&dispatch(s);
}
bool mw_frontend_original_move(MwFrontendOriginal*s,int direction){
    if(!s||s->failed||!s->main_menu||!s->input_enabled||s->pending_accept||(direction!=-1&&direction!=1))return false;
    uint32_t message=(s->alias_list||s->card_dialog)?(direction<0?0x72619778:0x911c0a4b):(direction<0?0x9120409e:0xb5971bf1);
    return enqueue(s,message,0,-1)&&dispatch(s);
}
bool mw_frontend_original_select(MwFrontendOriginal*s,unsigned selected){
    if(!s||s->failed||!s->main_menu||!s->input_enabled||s->pending_accept||selected>=s->choice_count)return false;
    if(s->card_dialog){unsigned visual=selected?0:1;return visual==s->selection?true:card_select(s,visual)&&dispatch(s);}
    if(s->alias_list)return select_alias_row(s,selected);
    unsigned old=s->selection;if(old==selected)return true;
    if(!mw_feng_scroller_select(&s->scroller,selected))return false;
    s->selection=selected;return focus(s,old,selected)&&refresh_header(s)&&dispatch(s);
}
unsigned mw_frontend_original_selected(const MwFrontendOriginal*s){return !s?0:s->card_dialog?(s->selection?0:1):s->selection;}
bool mw_frontend_original_accept(MwFrontendOriginal*s){
    if(!s||s->failed||!s->main_menu||!s->input_enabled||s->pending_accept)return false;
    if(s->card_dialog){
        if(!s->card_has_button)return false;
        int at=find_hash(s,0xb8a7c6ccu+s->selection);if(at<0)return false;
        s->pending_accept=true;return enqueue(s,0x0c407210,s->nodes[at].object.guid,at)&&dispatch(s);
    }
    if(s->alias_list)return enqueue(s,0x406415e3,0,-1)&&dispatch(s);
    int index=find_hash(s,0x4b4e388au+s->selection);
    return index>=0&&enqueue(s,0x0c407210,s->nodes[index].object.guid,index)&&dispatch(s);
}
bool mw_frontend_original_take_action(MwFrontendOriginal*s,unsigned*selected){
    if(!s||s->failed||!selected||!s->action_ready)return false;
    *selected=s->pending_back?UINT32_MAX:mw_frontend_original_selected(s);s->action_ready=false;return true;
}
bool mw_frontend_original_take_sound(MwFrontendOriginal*s,uint32_t*hash){
    if(!s||!hash||!s->sound_count)return false;
    *hash=s->sound_events[0];s->sound_count--;memmove(s->sound_events,s->sound_events+1,s->sound_count*sizeof *s->sound_events);return true;
}
void mw_frontend_original_close(MwFrontendOriginal*s){if(!s)return;
    /* Unit0 supports an empty binding in the pinned SDK. Do not retain a
     * context pointer into a texture object whose owning scene is freed. */
    if(s->texture_count)C3D_TexBind(0,NULL);
    for(unsigned i=0;i<MAX_RESOURCES;i++){if(s->resources[i].loaded)C3D_TexDelete(&s->resources[i].texture);free(s->resources[i].font_bytes);}if(s->nodes)for(uint32_t i=0;i<s->package.object_count;i++){free(s->nodes[i].state);free(s->nodes[i].text);}free(s->nodes);if(s->vertices)linearFree(s->vertices);free(s->package_bytes);free(s->math_bytes);free(s->language_bytes);free(s->card_locale_bytes);free(s);}
bool mw_frontend_original_step(MwFrontendOriginal*s,float seconds){
    if(!s||s->failed||!isfinite(seconds)||seconds<0||seconds>1)return false;
    int32_t delta=(int32_t)(seconds*1200.f);
    for(uint32_t i=0;i<s->package.object_count;i++){
        Node*n=s->nodes+i;MwFengPlayerEvent pending[64];MwFengPlayerEvents events={pending,64,0};
        int r=mw_feng_player_step(&n->player,&n->object,delta,&s->math,n->state,n->object.static_data.bytes,&s->scratch,&events);
        if(r!=1)return fail(s,"Original UI playback rejected",n->object.guid);
        n->object.flags=n->player.flags;
        for(size_t e=0;e<events.count;e++){
            if(pending[e].target==0xffffffffu){if(!game_message(s,pending[e].event_id,(int)i))return false;}
            else if(!enqueue(s,pending[e].event_id,pending[e].target,(int)i))return false;
        }
    }
    if(!dispatch(s))return false;
    if(s->scroller_ready&&!s->scroller.delay){
        MwFengScrollerPose poses[10];if(!mw_feng_scroller_frame(&s->scroller,seconds,poses,10))return fail(s,"Original icon scroller rejected",0);
        for(unsigned i=0;i<s->choice_count+4;i++){
            int index=find_hash(s,slot_hash(i));if(index<0)return false;Node*n=s->nodes+index;MwFengObjectData data;
            if(!mw_feng_state_object_data(n->state,n->object.static_data.bytes,&data))return false;
            data.position[0]=poses[i].center_x;data.position[1]=poses[i].center_y;data.size[0]=poses[i].width;data.size[1]=poses[i].height;
            if(poses[i].color_valid)for(unsigned c=0;c<4;c++)data.color_bgra[c]=(poses[i].color_argb>>(c*8))&255;
            memcpy(n->state,&data,sizeof data);
            if(poses[i].visible)n->player.flags&=~1u;else n->player.flags|=1u;
            n->object.flags=n->player.flags;
        }
    }return true;
}
static bool emit_quad(MwFrontendOriginal*s,const MwFengQuad*q,unsigned texture){
    if(s->vertex_count>MAX_VERTICES-6)return fail(s,"Original UI vertex budget exceeded",s->vertex_count);
    const unsigned indices[]={0,1,2,0,2,3};unsigned first=s->vertex_count;
    for(unsigned i=0;i<6;i++){
        const MwFengQuadVertex*v=q->vertices+indices[i];WorldVertex*out=s->vertices+s->vertex_count++;
        out->position[0]=v->x;out->position[1]=v->y*.5f;out->position[2]=v->z;
        /* Original NFR rows are retained top-to-bottom. PICA samples V from
         * the lower edge; adapt the sampler coordinates, not the asset pixels. */
        out->uv[0]=v->u;out->uv[1]=1-v->v;
        for(unsigned c=0;c<4;c++)out->color[c]=fminf(1,((v->epoly_rgba>>(24-c*8))&255)*(q->raster_color_scale/255.f));
    }
    if(s->batch_count&&s->batches[s->batch_count-1].texture==texture)s->batches[s->batch_count-1].count+=6;
    else s->batches[s->batch_count++]=(Batch){first,6,texture};
    return true;
}
typedef struct {MwFrontendOriginal*s;Node*node;unsigned texture;const float *transform;} TextSink;
static bool text_quad(void*context,const MwFengTextQuad*g){
    TextSink*t=context;MwFengQuad q;uint32_t c=0;const int32_t *v=t->node->color;
    if(!mw_feng_quad_color(v,&c))return false;
    uint32_t colors[4]={c,c,c,c};
    if(mw_feng_quad_rect(t->transform,g->x0,g->y0,g->x1,g->y1,g->z,g->u0,g->v0,g->u1,g->v1,colors,&q)!=1)return false;
    return emit_quad(t->s,&q,t->texture);
}
static uint32_t tag_word(const Node*n,const char tag[2]){MwFengSpan p;return mw_feng_object_tag(&n->object,tag,&p)&&p.bytes==4?word(p.data):0;}
bool mw_frontend_original_draw(MwFrontendOriginal*s,shaderProgram_s*program,int projection_loc,int model_loc){
    if(!s||s->failed||!program)return false;
    unsigned order[MAX_NODES],count=0;s->vertex_count=s->batch_count=0;
    for(uint32_t i=0;i<s->package.object_count;i++){
        Node*n=s->nodes+i;MwFengObjectData d;if(!mw_feng_state_object_data(n->state,n->object.static_data.bytes,&d))return false;
        Node*p=n->parent>=0?s->nodes+n->parent:NULL;uint8_t pc[4];if(p)for(unsigned c=0;c<4;c++)pc[c]=(uint8_t)fmaxf(0,fminf(255,(float)p->color[c]));
        n->visible=(!p||p->visible)&&d.color_bgra[3]!=0;
        if(!n->visible)continue;
        if(!mw_feng_transform(&d,1,p?p->render:NULL,p?pc:NULL,n->render,n->color))return false;
        if(n->object.type==5){if(mw_feng_quad_group_traversal(&d,p?p->traversal:NULL,NULL,n->traversal,n->traversal_view)!=1)return false;continue;}
        if(n->object.flags&9)continue;
        if(mw_feng_quad_sort_depth(&d,p?p->traversal_view:NULL,&n->depth)!=1)return false;
        if(n->depth<=0)continue;
        unsigned at=count;while(at&&s->nodes[order[at-1]].depth>n->depth){order[at]=order[at-1];at--;}order[at]=i;count++;
    }
    for(unsigned i=0;i<count;i++){
        /* Original FEGameInterface::RenderObjectList predecrements Count:
         * consume the stable ascending sort in reverse, including its ties. */
        Node*n=s->nodes+order[count-1-i];unsigned resource=n->texture_index;if(resource>=s->resource_count)return fail(s,"Original UI resource index rejected",resource);
        Resource*r=s->resources+resource;if(!load_texture(s,resource))return false;
        unsigned first=s->vertex_count;
        if(n->object.type==1){MwFengImageData d;memcpy(&d,n->state,sizeof d);MwFengQuad q;
            if(mw_feng_quad_make(1,n->object.flags,&d,NULL,n->render,n->color,r->texture.width,r->texture.height,0,&q)!=1||!emit_quad(s,&q,resource))return false;
        }else if(n->object.type==2){MwFengTextMetrics metrics;MwFengTextRequest request={n->text,n->text_length,n->object.flags,tag_word(n,"Sj"),tag_word(n,"Sw"),(int32_t)tag_word(n,"Sl"),(uint16_t)(uintptr_t)n->text};float scale=1,scaled[16];const float *transform=n->render;
            if(mw_feng_text_scale_x(&r->font,&request,&scale)!=MW_FENG_TEXT_OK)return fail(s,"Original UI text width rejected",n->object.guid);
            if(scale!=1){if(!mw_feng_text_scale_transform(n->render,scale,scaled))return false;transform=scaled;}
            TextSink sink={s,n,resource,transform};
            if(mw_feng_text_layout(&r->font,&request,text_quad,&sink,&metrics)!=MW_FENG_TEXT_OK)return fail(s,"Original UI text layout rejected",n->object.guid);
        }else return fail(s,"Original title object type unsupported",n->object.type);
        if(first<s->vertex_count){
            /* Use one anchor for the entire text run, never per glyph. */
            float left=s->vertices[first].position[0],right=left;
            for(unsigned j=first+1;j<s->vertex_count;j++){
                float x=s->vertices[j].position[0];
                if(x<left)left=x;
                if(x>right)right=x;
            }
            RockportLayoutX layout=rockport_layout_x(left,right,n->object.type==1);
            for(unsigned j=first;j<s->vertex_count;j++){
                float *x=&s->vertices[j].position[0];
                *x=*x*layout.scale+layout.offset;
            }
        }
    }
#ifdef NFS_QA_FENG
    static unsigned diagnostic_frame;
    if(diagnostic_frame==0||diagnostic_frame==300){
        char path[512];snprintf(path,sizeof path,"sdmc:/3ds/nfsmw-rockport/frontend-qa-%u.txt",diagnostic_frame);FILE*f=fopen(path,"wb");
        if(f){fprintf(f,"queued=%u vertices=%u batches=%u continue=%u\n",count,s->vertex_count,s->batch_count,s->can_continue);
            for(unsigned i=0;i<count;i++){Node*n=s->nodes+order[i];MwFengObjectData*d=(void*)n->state;fprintf(f,"node %08lx type%lu resource%lu depth%g color %ld,%ld,%ld,%ld sourcecolor %ld,%ld,%ld,%ld script%08lx time%ld\n",(unsigned long)n->object.guid,(unsigned long)n->object.type,(unsigned long)n->object.resource_index,n->depth,(long)n->color[0],(long)n->color[1],(long)n->color[2],(long)n->color[3],(long)d->color_bgra[0],(long)d->color_bgra[1],(long)d->color_bgra[2],(long)d->color_bgra[3],(unsigned long)n->player.script_id,(long)n->player.time_units);}
            for(unsigned i=0;i<s->batch_count;i++){Batch*b=s->batches+i;WorldVertex*v=s->vertices+b->first;fprintf(f,"batch %u tex%08lx count%u pos%g,%g,%g uv%g,%g color%g,%g,%g,%g\n",i,(unsigned long)s->resources[b->texture].key,b->count,v->position[0],v->position[1],v->position[2],v->uv[0],v->uv[1],v->color[0],v->color[1],v->color[2],v->color[3]);}fclose(f);}
    }diagnostic_frame++;
#endif
    C3D_Mtx projection,identity;Mtx_OrthoTilt(&projection,0,400,240,0,0,2,true);Mtx_Identity(&identity);
    C3D_BindProgram(program);C3D_SetAttrInfo(&s->attributes);C3D_SetBufInfo(&s->buffer);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,projection_loc,&projection);C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,model_loc,&identity);
    C3D_CullFace(GPU_CULL_NONE);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_AlphaTest(false,GPU_ALWAYS,0);
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
    C3D_TexEnv *env=C3D_GetTexEnv(0);C3D_TexEnvInit(env);C3D_TexEnvSrc(env,C3D_Both,GPU_TEXTURE0,GPU_PRIMARY_COLOR,0);C3D_TexEnvFunc(env,C3D_Both,GPU_MODULATE);
    for(unsigned i=1;i<6;i++)C3D_TexEnvInit(C3D_GetTexEnv(i));
    GSPGPU_FlushDataCache(s->vertices,s->vertex_count*sizeof *s->vertices);
    for(unsigned i=0;i<s->batch_count;i++){
        Batch*b=s->batches+i;Resource*r=s->resources+b->texture;
        C3D_AlphaTest(r->alpha_usage==1,GPU_GREATER,40);
        C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,r->source_blend?GPU_SRC_ALPHA:GPU_ONE,
            r->source_blend==0?GPU_ZERO:r->source_blend==2?GPU_ONE:GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
        C3D_TexBind(0,&r->texture);C3D_DrawArrays(GPU_TRIANGLES,b->first,b->count);
    }return true;
}
bool mw_frontend_original_can_continue(const MwFrontendOriginal*s){return s&&!s->failed&&s->can_continue&&s->input_enabled;}
const char *mw_frontend_original_error(const MwFrontendOriginal*s){return !s?"Original title assets unavailable":*s->error?s->error:"Original frontend composition rejected";}
const char *mw_frontend_original_open_error(void){return open_error;}
