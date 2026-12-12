#include "mw_feng_player.h"
#include "mw_feng_messages.h"
#include <math.h>
#include <string.h>
enum { DIRTY=1u<<25,TRANSFORM=1u<<24,COLOR=1u<<23,CODE=1u<<22 };
typedef struct { MwFengScriptView script;int32_t from,to; } EventRange;
static float f32(float v){volatile float r=v;return r;}
static float value(uint32_t w){float v;memcpy(&v,&w,4);return v;}
static uint32_t bits(float v){uint32_t w;memcpy(&w,&v,4);return w;}
static bool range_valid(const void *p,size_t bytes){return p&&bytes<=(size_t)(UINTPTR_MAX-(uintptr_t)p);}
static bool overlap(const void*a,size_t na,const void*b,size_t nb){if(!na||!nb)return false;uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;return x<=y?y-x<na:x-y<nb;}
static bool object_ok(const MwFengObject *o,const void *state,size_t bytes){
    return o&&range_valid(state,bytes)&&range_valid(o->static_data.data,o->static_data.bytes)&&o->static_data.bytes>=68&&o->static_data.bytes<=4096&&
        o->static_data.bytes%4==0&&bytes>=o->static_data.bytes&&!overlap(state,bytes,o->chunk.data,o->chunk.bytes)&&!(o->flags&(1u<<20));
}
static int script_get(const MwFengObject *o,uint32_t id,MwFengScriptView *s){
    int status=mw_feng_state_find_script(o,id,s);if(status!=1)return status;
    if(s->track_count>MW_FENG_PLAYER_MAX_TRACKS||s->length_time_units<0||s->length_time_units>=0x7fffff)return MW_FENG_STATE_UNSUPPORTED;
    return 1;
}
static void compose(const float base[4],const float delta[4],float out[4]){
    float x=fmaf(delta[1],base[2],-f32(delta[2]*base[1]));
    float y=fmaf(delta[2],base[0],-f32(delta[0]*base[2]));
    float z=fmaf(delta[0],base[1],-f32(delta[1]*base[0]));
    out[0]=f32(x+fmaf(delta[0],base[3],f32(base[0]*delta[3])));
    out[1]=f32(y+fmaf(delta[1],base[3],f32(base[1]*delta[3])));
    out[2]=f32(z+fmaf(delta[2],base[3],f32(base[2]*delta[3])));
    float dot=fmaf(delta[0],base[0],f32(delta[1]*base[1]));dot=fmaf(delta[2],base[2],dot);out[3]=fmaf(delta[3],base[3],-dot);
}
static int setup(MwFengPlayer *p,const MwFengScriptView *s,const void *state){
    memset(p->tracks,0,sizeof p->tracks);p->track_count=s->track_count;
    for(uint32_t i=0;i<s->track_count;i++){
        MwFengTrackView t;if(!mw_feng_script_track(s,i,&t))return 0;
        if(t.offset_bytes>508)return -1;
        if(t.interpolation>=3&&t.interpolation<5&&t.key_count>1){
            uint32_t base[4],current[4]={0};int32_t unused;
            if(!mw_feng_track_key(&t,0,&unused,base))return 0;
            memcpy(current,(const unsigned char*)state+t.offset_bytes,t.parameter_size);
            unsigned count=t.parameter_size/4;
            if(t.parameter_type==1||t.parameter_type==6){for(unsigned n=0;n<count;n++)p->tracks[i].first_delta[n]=current[n]-base[n];}
            else if(t.parameter_type>=2&&t.parameter_type<=4){for(unsigned n=0;n<count;n++){float v=f32(value(current[n])-value(base[n]));if(!isfinite(v))return 0;p->tracks[i].first_delta[n]=bits(v);}}
            else if(t.parameter_type==5&&count==4){
                float a[4],b[4],out[4];for(unsigned n=0;n<4;n++){a[n]=value(base[n]);b[n]=value(current[n]);if(n<3)a[n]=-a[n];}
                compose(a,b,out);for(unsigned n=0;n<4;n++){if(!isfinite(out[n]))return 0;p->tracks[i].first_delta[n]=bits(out[n]);}
            }else return -1;
            p->tracks[i].override_first=true;
        }
    }
    return 1;
}
static int workspace(const MwFengObject *o,void *state,size_t bytes,MwFengStateScratch *scratch){
    if(!object_ok(o,state,bytes)||!scratch||!range_valid(scratch->staging,scratch->staging_bytes))return 0;
    if(scratch->staging_bytes<o->static_data.bytes)return -3;
    if(overlap(state,bytes,scratch->staging,scratch->staging_bytes)||overlap(scratch->staging,scratch->staging_bytes,o->chunk.data,o->chunk.bytes))return 0;
    if(scratch->key_capacity>SIZE_MAX/sizeof(MwFengKey))return 0;
    size_t key_bytes=scratch->key_capacity*sizeof(MwFengKey);
    if(key_bytes&&(!range_valid(scratch->keys,key_bytes)||(uintptr_t)scratch->keys%_Alignof(MwFengKey)||
        overlap(scratch->keys,key_bytes,state,bytes)||overlap(scratch->keys,key_bytes,scratch->staging,scratch->staging_bytes)||overlap(scratch->keys,key_bytes,o->chunk.data,o->chunk.bytes)))return 0;
    return 1;
}
static bool player_alias(const MwFengPlayer *p,const MwFengObject *o,const void *state,size_t bytes,const MwFengStateScratch *scratch){
    return overlap(p,sizeof(*p),state,bytes)||overlap(p,sizeof(*p),o->chunk.data,o->chunk.bytes)||
        (scratch&&(overlap(p,sizeof(*p),scratch->staging,scratch->staging_bytes)||
                   (scratch->key_capacity<=SIZE_MAX/sizeof(MwFengKey)&&overlap(p,sizeof(*p),scratch->keys,scratch->key_capacity*sizeof(MwFengKey)))));
}
static int evaluate(MwFengPlayer *p,const MwFengScriptView *s,uint32_t index,const MwFengKeyMath *math,MwFengStateScratch *scratch,bool fast){
    MwFengPlayerTrack *cache=p->tracks+index;if(fast&&cache->fast)return 1;
    MwFengTrackView t;if(!mw_feng_script_track(s,index,&t))return 0;
    if(t.offset_bytes>508)return -1;
    if(t.key_count>scratch->key_capacity)return -3;
    for(uint32_t j=0;j<t.key_count;j++)if(!mw_feng_track_key(&t,j,&scratch->keys[j].time_units,scratch->keys[j].words))return 0;
    if(cache->override_first&&t.key_count>1)memcpy(scratch->keys[1].words,cache->first_delta,sizeof cache->first_delta);
    MwFengKeyTrack track={t.parameter_type,t.parameter_size,t.interpolation,(uint8_t)(t.action&127),t.length_time_units,scratch->keys,t.key_count};
    uint32_t result[4]={0};memcpy(result,(unsigned char*)scratch->staging+t.offset_bytes,t.parameter_size);
    int status=mw_feng_key_evaluate(&track,p->time_units,math,result);if(status!=1)return status;
    memcpy((unsigned char*)scratch->staging+t.offset_bytes,result,t.parameter_size);
    if(fast&&t.key_count==1)cache->fast=true;
    return 1;
}
static int update_tracks(MwFengPlayer *p,const MwFengScriptView *s,const MwFengKeyMath *math,MwFengStateScratch *scratch){
    if(s->track_count){
        MwFengTrackView first;if(!mw_feng_script_track(s,0,&first))return 0;
        if(first.offset_bytes==0){
            if(p->tracks[0].fast)p->flags&=p->hold_dirty_flags|~COLOR;else p->flags|=COLOR;
            int status=evaluate(p,s,0,math,scratch,true);if(status!=1)return status;
        }else p->flags&=p->hold_dirty_flags|~COLOR;
    }else p->flags&=p->hold_dirty_flags|~COLOR;
    uint32_t alpha;memcpy(&alpha,(unsigned char*)scratch->staging+12,4);bool all_fast=true;
    if(alpha)for(uint32_t i=0;i<s->track_count;i++){
        all_fast=all_fast&&p->tracks[i].fast;
        int status=evaluate(p,s,i,math,scratch,true);if(status!=1)return status;
    }
    if(all_fast)p->flags&=p->hold_dirty_flags|~TRANSFORM;else p->flags|=TRANSFORM;
    if(p->flags&(CODE|COLOR|TRANSFORM))p->flags|=DIRTY;
    return 1;
}
/* Event bytes stay authored and ordered. This reproduces the original
 * IssueScriptMessages range filter, but never invokes an external callback. */
typedef struct { MwFengPlayerEvents *out;size_t count;uint32_t script_id;bool emit; } EventSink;
static bool event_visit(void *user,const MwFengEvent *event){
    EventSink *sink=user;
    if(sink->emit)sink->out->data[sink->count]=(MwFengPlayerEvent){sink->script_id,event->message_id,event->target,event->time_units};
    sink->count++;return true;
}
static int events(const EventRange *ranges,unsigned count,MwFengPlayerEvents *out,bool emit){
    EventSink sink={out,0,0,emit};
    for(unsigned r=0;r<count;r++){
        MwFengEvents view;if(!mw_feng_script_events(&ranges[r].script,&view))return 0;
        sink.script_id=ranges[r].script.id;
        MwFengMessagesStatus status=mw_feng_events_visit(&view,ranges[r].from,ranges[r].to,event_visit,&sink);
        if(status!=MW_FENG_MESSAGES_OK)return status==MW_FENG_MESSAGES_UNSUPPORTED?-1:0;
    }
    if(!emit&&sink.count&&(!out||!out->data||out->capacity<sink.count)){if(out)out->count=sink.count;return MW_FENG_PLAYER_EVENTS_PENDING;}
    if(emit&&out)out->count=sink.count;
    return 1;
}
int mw_feng_player_select(MwFengPlayer *player,const MwFengObject *o,uint32_t id,bool force,const void *state,size_t bytes){
    if(!player||!player->initialized||!object_ok(o,state,bytes)||player_alias(player,o,state,bytes,NULL))return 0;
    if(!force&&player->script_id==id)return 1;
    MwFengScriptView s;int status=script_get(o,id,&s);if(status!=1)return status;
    MwFengPlayer next=*player;status=setup(&next,&s,state);if(status!=1)return status;
    next.script_id=id;next.time_units=0;*player=next;return 1;
}
int mw_feng_player_initialize(MwFengPlayer *player,const MwFengObject *o,const MwFengKeyMath *math,void *state,size_t bytes,MwFengStateScratch *scratch){
    if(!player)return 0;
    int status=workspace(o,state,bytes,scratch);if(status!=1)return status;
    if(player_alias(player,o,state,bytes,scratch))return 0;
    MwFengScriptView s;status=script_get(o,MW_FENG_INIT_SCRIPT_ID,&s);if(status!=1)return status;
    status=mw_feng_state_static(o,scratch->staging,scratch->staging_bytes);if(status!=1)return status;
    MwFengPlayer next;memset(&next,0,sizeof next);next.flags=o->flags;next.script_id=s.id;next.initialized=true;
    status=setup(&next,&s,scratch->staging);if(status!=1)return status;
    for(uint32_t i=0;i<s.track_count;i++){status=evaluate(&next,&s,i,math,scratch,false);if(status!=1)return status;}
    memcpy(state,scratch->staging,o->static_data.bytes);*player=next;return 1;
}
int mw_feng_player_step(MwFengPlayer *player,const MwFengObject *o,int32_t delta,const MwFengKeyMath *math,void *state,size_t bytes,MwFengStateScratch *scratch,MwFengPlayerEvents *event_output){
    if(!player||!player->initialized||player->time_units<0||player->time_units>0x7fffff||delta< -0x7fffff||delta>0x7fffff)return 0;
    int status=workspace(o,state,bytes,scratch);if(status!=1)return status;
    if(player_alias(player,o,state,bytes,scratch))return 0;
    MwFengScriptView s;status=script_get(o,player->script_id,&s);if(status!=1)return status;
    if(s.track_count!=player->track_count)return 0;
    MwFengPlayer next=*player;int32_t previous=next.time_units;int64_t advanced=(int64_t)previous+delta;
    if(advanced>0x7fffff)return -1;
    next.time_units=advanced<0?0:(int32_t)advanced;
    if(next.flags&(CODE|COLOR|TRANSFORM))next.flags|=DIRTY;else next.flags&=next.hold_dirty_flags|~DIRTY;
    memcpy(scratch->staging,state,o->static_data.bytes);EventRange ranges[2];unsigned range_count=0;
    if(next.time_units>=s.length_time_units){
        if(s.has_chain&&s.chain_to_id){
            status=update_tracks(&next,&s,math,scratch);if(status!=1)return status;
            int32_t over=next.time_units-s.length_time_units;
            ranges[range_count++]=(EventRange){s,previous,s.length_time_units};
            status=script_get(o,s.chain_to_id,&s);if(status!=1)return status;
            status=setup(&next,&s,scratch->staging);if(status!=1)return status;
            next.script_id=s.id;next.time_units=over;ranges[range_count++]=(EventRange){s,0,over};
        }else switch(s.flags&3){
        case 0:ranges[range_count++]=(EventRange){s,previous,s.length_time_units};next.time_units=s.length_time_units+1;break;
        case 1:
            if(s.length_time_units>0){ranges[range_count++]=(EventRange){s,previous,s.length_time_units};next.time_units%=s.length_time_units;ranges[range_count++]=(EventRange){s,0,next.time_units};status=setup(&next,&s,scratch->staging);if(status!=1)return status;}
            else next.time_units=0;
            break;
        case 2:if(s.length_time_units>0)next.time_units%=s.length_time_units*2;else next.time_units=0;break;
        default:break;
        }
    }else if((s.flags&3)==2&&previous>=s.length_time_units){
        ranges[range_count++]=(EventRange){s,previous-s.length_time_units,0};ranges[range_count++]=(EventRange){s,0,next.time_units};
    }else ranges[range_count++]=(EventRange){s,previous,next.time_units};
    bool stable=previous==next.time_units&&previous==s.length_time_units+1&&!(next.flags&CODE);
    if(!stable){status=update_tracks(&next,&s,math,scratch);if(status!=1)return status;}
    if(stable)next.flags&=next.hold_dirty_flags|~(TRANSFORM|COLOR);
    next.flags&=next.hold_dirty_flags|~CODE;if(next.flags&(CODE|COLOR|TRANSFORM))next.flags|=DIRTY;
    status=events(ranges,range_count,event_output,false);if(status!=1)return status;
    if(event_output){
        if(event_output->capacity>SIZE_MAX/sizeof(MwFengPlayerEvent))return 0;
        size_t event_bytes=event_output->capacity*sizeof(MwFengPlayerEvent);
        if(event_output->data&&(!range_valid(event_output->data,event_bytes)||overlap(event_output->data,event_bytes,state,bytes)||overlap(event_output->data,event_bytes,player,sizeof(*player))||overlap(event_output->data,event_bytes,scratch->staging,scratch->staging_bytes)||overlap(event_output->data,event_bytes,scratch->keys,scratch->key_capacity*sizeof(MwFengKey))||overlap(event_output->data,event_bytes,o->chunk.data,o->chunk.bytes)))return 0;
        status=events(ranges,range_count,event_output,true);if(status!=1)return status;}
    memcpy(state,scratch->staging,o->static_data.bytes);*player=next;return 1;
}
