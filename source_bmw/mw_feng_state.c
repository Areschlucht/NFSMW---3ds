#include "mw_feng_state.h"
#include <limits.h>
#include <string.h>
_Static_assert(sizeof(MwFengObjectData)==68,"Original FEObjData must be 68 bytes");
static uint32_t word(const unsigned char *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static bool range_valid(const void *p,size_t bytes){return p&&bytes<=(size_t)(UINTPTR_MAX-(uintptr_t)p);}
static bool overlap(const void *a,size_t na,const void *b,size_t nb){
    if(!na||!nb)return false;
    uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;return x<=y?y-x<na:x-y<nb;
}
static bool object_valid(const MwFengObject *o){
    return o&&range_valid(o->chunk.data,o->chunk.bytes)&&range_valid(o->static_data.data,o->static_data.bytes)&&
        o->static_data.bytes>=68&&o->static_data.bytes<=4096&&o->static_data.bytes%4==0;
}
static bool output_valid(const MwFengObject *o,void *state,size_t bytes){
    return object_valid(o)&&range_valid(state,bytes)&&bytes>=o->static_data.bytes&&
        !overlap(state,bytes,o->chunk.data,o->chunk.bytes);
}
static void copy_static(const MwFengObject *o,void *state){
    unsigned char *out=state;
    for(size_t at=0;at<o->static_data.bytes;at+=4){uint32_t native=word(o->static_data.data+at);memcpy(out+at,&native,4);}
}
int mw_feng_state_find_script(const MwFengObject *o,uint32_t id,MwFengScriptView *out){
    if(!object_valid(o)||!out)return MW_FENG_STATE_INVALID;
    for(uint32_t i=0;i<o->script_count;i++){
        MwFengScriptView s;if(!mw_feng_object_script(o,i,&s))return MW_FENG_STATE_INVALID;
        if(s.id==id){*out=s;return MW_FENG_STATE_OK;}
    }
    return MW_FENG_STATE_MISSING_SCRIPT;
}
static bool selected_script(const MwFengObject *o,const MwFengScriptView *requested,MwFengScriptView *out){
    if(!requested)return false;
    for(uint32_t i=0;i<o->script_count;i++){
        MwFengScriptView s;if(!mw_feng_object_script(o,i,&s))return false;
        if(s.tags.data==requested->tags.data&&s.tags.bytes==requested->tags.bytes){*out=s;return true;}
    }
    return false;
}
bool mw_feng_state_requirements(const MwFengScriptView *s,size_t *bytes,size_t *keys){
    if(!s||!bytes||!keys||bytes==keys||s->object_data_bytes<68||s->object_data_bytes>4096||s->track_count>65536)return false;
    size_t maximum=0;
    for(uint32_t i=0;i<s->track_count;i++){
        MwFengTrackView t;if(!mw_feng_script_track(s,i,&t))return false;
        if(t.key_count>maximum)maximum=t.key_count;
    }
    *bytes=s->object_data_bytes;*keys=maximum;return true;
}
int mw_feng_state_static(const MwFengObject *o,void *state,size_t bytes){
    if(!output_valid(o,state,bytes))return MW_FENG_STATE_INVALID;
    copy_static(o,state);return MW_FENG_STATE_OK;
}
static int workspace(const MwFengObject *o,const MwFengScriptView *s,void *state,size_t bytes,const MwFengStateScratch *scratch){
    size_t size,keys;
    if(!output_valid(o,state,bytes)||!scratch||!mw_feng_state_requirements(s,&size,&keys)||size!=o->static_data.bytes)return MW_FENG_STATE_INVALID;
    if(s->track_count>255)return MW_FENG_STATE_UNSUPPORTED;
    if(scratch->staging_bytes<size||scratch->key_capacity<keys)return MW_FENG_STATE_SCRATCH_TOO_SMALL;
    if(!range_valid(scratch->staging,scratch->staging_bytes)||
       (keys&&(!scratch->keys||scratch->key_capacity>SIZE_MAX/sizeof(MwFengKey)||
               !range_valid(scratch->keys,scratch->key_capacity*sizeof(MwFengKey))||
               (uintptr_t)scratch->keys%_Alignof(MwFengKey))))return MW_FENG_STATE_INVALID;
    size_t key_bytes=keys?scratch->key_capacity*sizeof(MwFengKey):0;
    if(overlap(state,bytes,scratch->staging,scratch->staging_bytes)||
       overlap(state,bytes,scratch->keys,key_bytes)||
       overlap(scratch->staging,scratch->staging_bytes,scratch->keys,key_bytes)||
       overlap(scratch->staging,scratch->staging_bytes,o->chunk.data,o->chunk.bytes)||
       overlap(scratch->keys,key_bytes,o->chunk.data,o->chunk.bytes))return MW_FENG_STATE_INVALID;
    return MW_FENG_STATE_OK;
}
static int apply_staged(const MwFengScriptView *s,int32_t time,const MwFengKeyMath *math,MwFengStateScratch *scratch){
    unsigned char *data=scratch->staging;
    for(uint32_t i=0;i<s->track_count;i++){
        MwFengTrackView t;if(!mw_feng_script_track(s,i,&t))return MW_FENG_STATE_INVALID;
        /* Original FEInterp wrappers sign-extend the stored LongOffset byte.
         * Negative writes outside original object state are not admitted. */
        if(t.offset_bytes>508)return MW_FENG_STATE_UNSUPPORTED;
        for(uint32_t j=0;j<t.key_count;j++)if(!mw_feng_track_key(&t,j,&scratch->keys[j].time_units,scratch->keys[j].words))return MW_FENG_STATE_INVALID;
        MwFengKeyTrack track={t.parameter_type,t.parameter_size,t.interpolation,t.action,t.length_time_units,scratch->keys,t.key_count};
        uint32_t result[4]={0};memcpy(result,data+t.offset_bytes,t.parameter_size);
        int status=mw_feng_key_evaluate(&track,time,math,result);
        if(status!=MW_FENG_KEY_OK)return status;
        memcpy(data+t.offset_bytes,result,t.parameter_size);
    }
    return MW_FENG_STATE_OK;
}
int mw_feng_state_apply(const MwFengObject *o,const MwFengScriptView *requested,int32_t time,const MwFengKeyMath *math,void *state,size_t bytes,MwFengStateScratch *scratch){
    if(!object_valid(o)||time< -0x7fffff||time>0x7fffff)return MW_FENG_STATE_INVALID;
    if(o->flags&(1u<<20))return MW_FENG_STATE_UNSUPPORTED;
    MwFengScriptView s;if(!selected_script(o,requested,&s))return MW_FENG_STATE_INVALID;
    int status=workspace(o,&s,state,bytes,scratch);if(status!=MW_FENG_STATE_OK)return status;
    memcpy(scratch->staging,state,o->static_data.bytes);
    status=apply_staged(&s,time,math,scratch);
    if(status==MW_FENG_STATE_OK)memcpy(state,scratch->staging,o->static_data.bytes);
    return status;
}
int mw_feng_state_initialize(const MwFengObject *o,const MwFengKeyMath *math,void *state,size_t bytes,MwFengStateScratch *scratch){
    if(!object_valid(o))return MW_FENG_STATE_INVALID;
    if(o->flags&(1u<<20))return MW_FENG_STATE_UNSUPPORTED;
    MwFengScriptView s;int status=mw_feng_state_find_script(o,MW_FENG_INIT_SCRIPT_ID,&s);
    if(status!=MW_FENG_STATE_OK)return status;
    status=workspace(o,&s,state,bytes,scratch);if(status!=MW_FENG_STATE_OK)return status;
    copy_static(o,scratch->staging);
    status=apply_staged(&s,0,math,scratch);
    if(status==MW_FENG_STATE_OK)memcpy(state,scratch->staging,o->static_data.bytes);
    return status;
}
bool mw_feng_state_object_data(const void *state,size_t bytes,MwFengObjectData *out){
    if(!state||!out||bytes<sizeof(*out))return false;
    MwFengObjectData data;memcpy(&data,state,sizeof data);memcpy(out,&data,sizeof data);return true;
}
