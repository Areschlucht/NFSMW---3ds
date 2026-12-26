#include "mw_game_audio.h"
#include <math.h>
#include <string.h>
static bool engine_stream_update(MwGameAudio*);
static void release(MwGameAudioClip*c){if(c->pcm)linearFree(c->pcm);memset(c,0,sizeof(*c));}
static void gain(int channel,float value){float mix[12]={value,value};ndspChnSetMix(channel,mix);}
static void configure(int channel,uint32_t rate){ndspChnWaveBufClear(channel);ndspChnReset(channel);ndspChnSetInterp(channel,NDSP_INTERP_LINEAR);ndspChnSetRate(channel,(float)rate);ndspChnSetFormat(channel,NDSP_FORMAT_STEREO_PCM16);}
static bool clip_load(MwGameAudioClip*out,const char*path,size_t cap,unsigned mode){
 MwMovie m={0};MwAudioStreamInfo info;
 if(!mw_audio_stream_open(&m,&info,path))return false;
 bool mono=mode==2 && info.original_channels==1;
 unsigned stride=mono ? 2 : 4;
 bool valid=(uint64_t)m.audio_frames*stride<=cap;
 if(mode)valid=valid&&(info.flags&1u)&&!(info.flags&2u)&&(mode!=1||info.reference_rpm>0);
 else valid=valid&&!info.flags;
 uint32_t start=mode?info.loop_start:0,end=mode?info.loop_end:m.audio_frames;
 if(!valid){mw_movie_close(&m);return false;}
 MwGameAudioClip next={.frames=end-start,.rate=m.sample_rate,.info=info};
 next.pcm=linearAlloc((size_t)next.frames*stride);if(!next.pcm){mw_movie_close(&m);return false;}
 unsigned char scratch[MW_MOVIE_AUDIO_BLOCK_BYTES];
 uint32_t first=start/4096,last=(end-1)/4096,done=0;
 for(uint32_t b=first;b<=last;b++){
  uint32_t count=0;if(!mw_movie_audio_block(&m,b,scratch,sizeof(scratch),&count))goto fail;
  uint32_t lo=b==first?start%4096:0,hi=b==last?(end-1)%4096+1:count;
  if(hi>count||lo>=hi)goto fail;
  if(mono){
   for(uint32_t i=lo;i<hi;++i){
    if(memcmp(scratch+i*4,scratch+i*4+2,2))goto fail;
    memcpy(next.pcm+(done+i-lo)*2,scratch+i*4,2);
   }
  }else memcpy(next.pcm+done*4,scratch+lo*4,(hi-lo)*4);
  done+=hi-lo;
 }
 if(done!=next.frames)goto fail;
 DSP_FlushDataCache(next.pcm,done*stride);mw_movie_close(&m);next.loaded=true;
 release(out);*out=next;return true;
fail:mw_movie_close(&m);release(&next);return false;
}
bool mw_game_audio_start(MwGameAudio*a,const char*path){
 if(!a||a->active||!path)return false;
 MwMovie m={0};MwAudioStreamInfo info;
 if(!mw_audio_stream_open(&m,&info,path))return false;
 if(info.flags){mw_movie_close(&m);return false;}
 memset(a,0,sizeof(*a));a->music=m;a->music_info=info;
 if(!mw_movie_audio_start(&a->stream,&a->music)){mw_movie_close(&a->music);memset(a,0,sizeof(*a));return false;}
 a->active=true;return true;
}
static bool select_music(MwGameAudio *a, const char *path, bool chain)
{
    if (!a || !a->active || !path) return false;
    MwMovie next = {0};
    MwAudioStreamInfo info;
    if (!mw_audio_stream_open(&next, &info, path)) return false;
    bool ok = !info.flags && (chain ? mw_movie_audio_chain_music(&a->stream, &next)
                                   : mw_movie_audio_swap_music(&a->stream, &next));
    mw_movie_close(&next);
    if (ok) a->music_info = info;
    return ok;
}
bool mw_game_audio_chain_music(MwGameAudio *a, const char *path)
{
    return select_music(a, path, true);
}
bool mw_game_audio_change_music(MwGameAudio *a, const char *path)
{
    return select_music(a, path, false);
}
bool mw_game_audio_update(MwGameAudio*a){return a&&a->active&&mw_movie_audio_update(&a->stream)&&engine_stream_update(a);}
bool mw_game_audio_muted(const MwGameAudio*a){return a&&a->active&&a->stream.muted_fallback;}
bool mw_game_audio_issued(const MwGameAudio*a){return a&&a->active&&a->stream.started&&!a->stream.muted_fallback&&!a->stream.failed;}
bool mw_game_audio_finished(MwGameAudio*a){return a&&a->active&&!a->stream.failed&&mw_movie_audio_finished(&a->stream);}
void mw_game_audio_pause(MwGameAudio*a,bool paused){
 if(!a||!a->active)return;
 mw_movie_audio_pause(&a->stream,paused);
 if(a->engine_stream.active){LightLock_Lock(&a->engine_stream.lock);a->engine_stream.paused=paused;LightLock_Unlock(&a->engine_stream.lock);LightEvent_Signal(&a->engine_stream.wake);}
 if(a->stream.ndsp_ready)for(int channel=1;channel<=1+MW_GAME_AUDIO_EFFECTS;channel++)ndspChnSetPaused(channel,paused);
}
/* Channel 4 belongs to menu navigation outside driving. Clear the NDSP
   queue before replacing either resident shift sample. */
static void release_shifts(MwGameAudio *a)
{
    if (a->shift_gear && a->stream.ndsp_ready) mw_game_audio_stop_effect(a,2);
    a->shift_gear=0;
    for (unsigned i=0;i<2;++i) release(&a->shift[i]);
}

static bool bind_shifts(MwGameAudio *a,const char *dir,uint32_t key,unsigned level)
{
    char path[192];
    int n=snprintf(path,sizeof path,"%s/%08lx.nsh",dir,(unsigned long)key);
    if (n<0 || n>=(int)sizeof path || level>4) return false;
    FILE *f=fopen(path,"rb");
    if (!f) return false;
    unsigned char data[48];
    bool ok=fread(data,1,sizeof data,f)==sizeof data && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if (!ok || memcmp(data,"NSH1",4) || memcmp(data+4,&key,4)) return false;
    uint32_t bank;
    memcpy(&bank,data+8+level*8,4);
    memcpy(a->shift_volume,data+12+level*8,4);
    for (unsigned i=0;i<2;i++) {
        n=snprintf(path,sizeof path,"%s/%08lx_%u.nag",dir,(unsigned long)bank,i);
        if (n<0 || n>=(int)sizeof path || a->shift_volume[i]>32767 ||
            !clip_load(&a->shift[i],path,MW_GAME_AUDIO_EFFECT_BYTES,0)) return false;
    }
    return true;
}

void mw_game_audio_shift(MwGameAudio *a,const char *dir,uint32_t key,unsigned level,
                         unsigned gear,float rpm,float volume)
{
    if (!a || !a->active || !a->stream.ndsp_ready) return;
    if (!key || a->stream.paused || a->stream.failed) {
        if (a->shift_gear) mw_game_audio_stop_effect(a,2);
        a->shift_gear=0;
        return;
    }
    if (key!=a->shift_key || level!=a->shift_level) {
        release_shifts(a);
        a->shift_key=key;
        a->shift_level=level;
        if (!bind_shifts(a,dir,key,level)) release_shifts(a);
    }
    unsigned previous=a->shift_gear;
    a->shift_gear=gear;
    if (gear<2 || previous<2 || previous==gear || !isfinite(rpm) ||
        !isfinite(volume) || volume<=0) return;
    unsigned up=gear>previous;
    MwGameAudioClip *c=&a->shift[up];
    if (!c->loaded || !a->shift_volume[up]) return;
    /* CARSFX_Shift::PlayShiftSnd, approximating the source cosine table
       with cosf. User effects volume substitutes for the DMix output. */
    float ratio=fminf(1,fmaxf(0,(truncf(rpm)-1500.f)/6500.f));
    float index=truncf(512.f-(ratio*.9f+.1f)*512.f);
    float level_gain=cosf(index*(1.570796327f/512.f))*a->shift_volume[up]/32767.f;
    configure(4,c->rate);
    memset(&c->wave,0,sizeof c->wave);
    c->wave.data_vaddr=c->pcm;
    c->wave.nsamples=c->frames;
    gain(4,level_gain*fminf(1,volume));
    ndspChnWaveBufAdd(4,&c->wave);
}

void mw_game_audio_stop(MwGameAudio*a){
 if(!a)return;
 mw_game_audio_engine_stream_stop(a);
 if(a->stream.ndsp_ready)for(int channel=1;channel<=1+MW_GAME_AUDIO_EFFECTS;channel++){ndspChnWaveBufClear(channel);ndspChnReset(channel);}
 mw_movie_audio_stop(&a->stream);mw_movie_close(&a->music);
 release_shifts(a);
 release(&a->traffic);
 release(&a->alternate);
 release(&a->engine);for(unsigned i=0;i<MW_GAME_AUDIO_EFFECTS;i++)release(a->effects+i);memset(a,0,sizeof(*a));
}
bool mw_game_audio_load_engine(MwGameAudio*a,const char*path){
 if(!a||!a->active||!a->stream.ndsp_ready||a->stream.failed||a->engine_stream.active||a->engine.wave.status==NDSP_WBUF_QUEUED||a->engine.wave.status==NDSP_WBUF_PLAYING)return false;
 return clip_load(&a->engine,path,MW_GAME_AUDIO_ENGINE_BYTES,1);
}
bool mw_game_audio_load_effect(MwGameAudio*a,unsigned slot,const char*path){
 if(!a||!a->active||slot>=MW_GAME_AUDIO_EFFECTS||!a->stream.ndsp_ready||a->stream.failed)return false;
 MwGameAudioClip*c=a->effects+slot;if(c->wave.status==NDSP_WBUF_QUEUED||c->wave.status==NDSP_WBUF_PLAYING)return false;
 return clip_load(c,path,MW_GAME_AUDIO_EFFECT_BYTES,0);
}
bool mw_game_audio_load_loop(MwGameAudio*a,unsigned slot,const char*path){
 if(!a||!a->active||slot>=MW_GAME_AUDIO_EFFECTS||!a->stream.ndsp_ready||a->stream.failed)return false;
 MwGameAudioClip*c=a->effects+slot;if(c->wave.status==NDSP_WBUF_QUEUED||c->wave.status==NDSP_WBUF_PLAYING)return false;
 return clip_load(c,path,MW_GAME_AUDIO_EFFECT_BYTES,2);
}
/* Borrow UI error channel 5 during driving. Keep both clips resident,
   and clear the queue before moving any NDSP wave descriptor. */
bool mw_game_audio_load_traffic(MwGameAudio *a,const char *path)
{
    return a && a->active && !a->traffic_live && a->stream.ndsp_ready &&
        !a->stream.failed && clip_load(&a->traffic,path,MW_GAME_AUDIO_EFFECT_BYTES,2);
}

void mw_game_audio_traffic(MwGameAudio *a,float left,float right)
{
    if (!a || !a->active || !a->stream.ndsp_ready) return;
    bool live=!a->stream.failed && !a->stream.paused && isfinite(left) && isfinite(right)
        && (left>0 || right>0);
    if (live != a->traffic_live) {
        if (live && !a->traffic.loaded) return;
        mw_game_audio_stop_effect(a,3);
        MwGameAudioClip previous=a->effects[3];
        a->effects[3]=a->traffic;
        a->traffic=previous;
        a->traffic_live=live;
        if (live) (void)mw_game_audio_effect(a,3,0);
    }
    if (live) {
        float mix[12]={fminf(1,fmaxf(0,left)),fminf(1,fmaxf(0,right))};
        ndspChnSetMix(5,mix);
    }
}

bool mw_game_audio_load_boost(MwGameAudio *a,const char *path)
{
    return a && a->active && !a->boosting && a->stream.ndsp_ready &&
           !a->stream.failed && clip_load(&a->alternate,path,MW_GAME_AUDIO_EFFECT_BYTES,2);
}

void mw_game_audio_air(MwGameAudio *a,float wind,float boost_gain)
{
    if (!a || !a->active || !a->stream.ndsp_ready) return;
    bool boost=isfinite(boost_gain) && boost_gain>0;
    if (boost && !a->boosting && !a->alternate.loaded) boost=false;
    if (boost != a->boosting) {
        /* NDSP retains a pointer to the wave until the queue is cleared. */
        mw_game_audio_stop_effect(a,7);
        MwGameAudioClip previous=a->effects[7];
        a->effects[7]=a->alternate;
        a->alternate=previous;
        a->boosting=boost;
    }
    mw_game_audio_loop_gain(a,7,boost ? boost_gain : wind);
}

void mw_game_audio_stop_effect(MwGameAudio*a,unsigned slot){
 if(!a||!a->active||slot>=MW_GAME_AUDIO_EFFECTS||!a->stream.ndsp_ready)return;
 int channel=2+(int)slot;ndspChnWaveBufClear(channel);ndspChnReset(channel);memset(&a->effects[slot].wave,0,sizeof(ndspWaveBuf));
}
bool mw_game_audio_engine(MwGameAudio*a,float rpm,float level,bool enabled){
 if(!a||!a->active||!a->stream.ndsp_ready||a->stream.failed||a->engine_stream.active)return false;
 MwGameAudioClip*c=&a->engine;
 if(!enabled){ndspChnWaveBufClear(1);ndspChnReset(1);memset(&c->wave,0,sizeof(c->wave));return true;}
 if(!c->loaded||!isfinite(rpm)||rpm<=0||!isfinite(level)||level<0||level>1||!isfinite(c->info.reference_rpm)||c->info.reference_rpm<=0)return false;
 float ratio=rpm/c->info.reference_rpm;if(ratio<.25f||ratio>4||a->stream.paused)return false;
 if(c->wave.status!=NDSP_WBUF_QUEUED&&c->wave.status!=NDSP_WBUF_PLAYING){
  configure(1,c->rate);memset(&c->wave,0,sizeof(c->wave));c->wave.data_vaddr=c->pcm;c->wave.nsamples=c->frames;c->wave.looping=true;ndspChnWaveBufAdd(1,&c->wave);
 }
 ndspChnSetRate(1,(float)c->rate*ratio);gain(1,level);return true;
}
bool mw_game_audio_effect(MwGameAudio*a,unsigned slot,float level){
 if(!a||!a->active||!a->stream.ndsp_ready||a->stream.failed||a->stream.paused||slot>=MW_GAME_AUDIO_EFFECTS||!isfinite(level)||level<0||level>1)return false;
 MwGameAudioClip*c=a->effects+slot;if(!c->loaded)return false;
 int channel=2+(int)slot;configure(channel,c->rate);
 if((c->info.flags&1u)&&c->info.original_channels==1)ndspChnSetFormat(channel,NDSP_FORMAT_MONO_PCM16);
 memset(&c->wave,0,sizeof(c->wave));c->wave.data_vaddr=c->pcm;c->wave.nsamples=c->frames;c->wave.looping=(c->info.flags&1u)!=0;gain(channel,level);ndspChnWaveBufAdd(channel,&c->wave);return true;
}

void mw_game_audio_loop_gain(MwGameAudio *a,unsigned slot,float level)
{
 if(!a||!a->active||!a->stream.ndsp_ready||slot>=MW_GAME_AUDIO_EFFECTS)return;
 MwGameAudioClip *c=&a->effects[slot];
 if(!c->loaded||!(c->info.flags&1u))return;
 bool live=c->wave.status==NDSP_WBUF_PLAYING||c->wave.status==NDSP_WBUF_QUEUED;
 if(!isfinite(level)||level<=0||a->stream.failed||a->stream.paused){
  if(live)mw_game_audio_stop_effect(a,slot);
  return;
 }
 level=fminf(level,1);
 if(live)gain(2+(int)slot,level);
 else (void)mw_game_audio_effect(a,slot,level);
}

static void engine_worker(void*context){
 MwGameAudioEngineQueue*q=context;
 for(;;){
  unsigned slot=MW_GAME_AUDIO_ENGINE_QUEUES,sequence=0,generation;float rpm,load;
  LightLock_Lock(&q->lock);bool stop=q->stop;generation=q->generation;rpm=q->rpm;load=q->load;
  if(!stop&&q->enabled&&!q->paused)for(unsigned i=0;i<MW_GAME_AUDIO_ENGINE_QUEUES;i++)if(!q->state[i]){slot=i;q->state[i]=1;sequence=q->next_render++;break;}
  LightLock_Unlock(&q->lock);if(stop)return;
  if(slot==MW_GAME_AUDIO_ENGINE_QUEUES){LightEvent_Wait(&q->wake);continue;}
  int16_t*pcm=q->pcm+slot*MW_GAME_AUDIO_ENGINE_FRAMES;
  bool ok=q->render(q->context,pcm,MW_GAME_AUDIO_ENGINE_FRAMES,rpm,load);
  if(ok)DSP_FlushDataCache(pcm,MW_GAME_AUDIO_ENGINE_FRAMES*2);
  LightLock_Lock(&q->lock);
  if(!ok){q->failed=true;q->stop=true;q->state[slot]=0;}
  else if(generation==q->generation){q->serial[slot]=sequence;q->state[slot]=2;}
  else q->state[slot]=0;
  LightLock_Unlock(&q->lock);
 }
}
static bool engine_stream_update(MwGameAudio*a){
 MwGameAudioEngineQueue*q=&a->engine_stream;if(!q->active)return true;
 LightLock_Lock(&q->lock);
 if(q->failed){LightLock_Unlock(&q->lock);ndspChnWaveBufClear(1);return false;}
 for(unsigned i=0;i<MW_GAME_AUDIO_ENGINE_QUEUES;i++)if(q->state[i]==3&&q->wave[i].status==NDSP_WBUF_DONE){q->state[i]=0;LightEvent_Signal(&q->wake);}
 if(q->enabled&&!q->paused)for(unsigned count=0;count<MW_GAME_AUDIO_ENGINE_QUEUES;count++){
  unsigned slot=MW_GAME_AUDIO_ENGINE_QUEUES;
  for(unsigned i=0;i<MW_GAME_AUDIO_ENGINE_QUEUES;i++)if(q->state[i]==2&&q->serial[i]==q->next_queue){slot=i;break;}
  if(slot==MW_GAME_AUDIO_ENGINE_QUEUES)break;
  ndspWaveBuf*w=q->wave+slot;memset(w,0,sizeof(*w));w->data_vaddr=q->pcm+slot*MW_GAME_AUDIO_ENGINE_FRAMES;w->nsamples=MW_GAME_AUDIO_ENGINE_FRAMES;
  ndspChnWaveBufAdd(1,w);q->state[slot]=3;q->next_queue++;
 }
 LightLock_Unlock(&q->lock);return true;
}
bool mw_game_audio_engine_stream_start(MwGameAudio*a,uint32_t rate,MwGameAudioEngineRender render,void*context){
 if(!a||!a->active||!a->stream.ndsp_ready||a->engine.loaded||a->engine_stream.active||!render||rate<8000||rate>48000)return false;
 MwGameAudioEngineQueue*q=&a->engine_stream;memset(q,0,sizeof(*q));q->pcm=linearAlloc(MW_GAME_AUDIO_ENGINE_QUEUES*MW_GAME_AUDIO_ENGINE_FRAMES*2);
 if(!q->pcm)return false;
 q->render=render;q->context=context;q->active=true;q->sample_rate=rate;q->rate_ratio=1;q->paused=a->stream.paused;LightLock_Init(&q->lock);LightEvent_Init(&q->wake,RESET_ONESHOT);
 ndspChnWaveBufClear(1);ndspChnReset(1);ndspChnSetInterp(1,NDSP_INTERP_LINEAR);ndspChnSetRate(1,(float)rate);ndspChnSetFormat(1,NDSP_FORMAT_MONO_PCM16);gain(1,1);
 q->worker=threadCreate(engine_worker,q,16*1024,0x38,-2,false);
 if(!q->worker){linearFree(q->pcm);memset(q,0,sizeof(*q));return false;}
 return true;
}
bool mw_game_audio_engine_stream_input(MwGameAudio*a,float rpm,float load,bool enabled){
 if(!a||!a->active||!a->engine_stream.active||(enabled&&(!isfinite(rpm)||rpm<=0||!isfinite(load)||load<0||load>1)))return false;
 MwGameAudioEngineQueue*q=&a->engine_stream;LightLock_Lock(&q->lock);
 if(q->failed){LightLock_Unlock(&q->lock);return false;}
 if(q->enabled!=enabled){
  q->generation++;q->next_queue=q->next_render=0;
  ndspChnWaveBufClear(1);
  for(unsigned i=0;i<MW_GAME_AUDIO_ENGINE_QUEUES;i++)if(q->state[i]!=1)q->state[i]=0;
 }
 q->enabled=enabled;if(enabled){q->rpm=rpm;q->load=load;}LightLock_Unlock(&q->lock);LightEvent_Signal(&q->wake);return true;
}
void mw_game_audio_engine_stream_stop(MwGameAudio*a){
 if(!a)return;
 MwGameAudioEngineQueue*q=&a->engine_stream;if(!q->active)return;
 LightLock_Lock(&q->lock);q->stop=true;LightLock_Unlock(&q->lock);LightEvent_Signal(&q->wake);
 if(q->worker){threadJoin(q->worker,UINT64_MAX);threadFree(q->worker);}
 if(a->stream.ndsp_ready){ndspChnWaveBufClear(1);ndspChnReset(1);}
 if(q->pcm)linearFree(q->pcm);
 memset(q,0,sizeof(*q));
}

bool mw_game_audio_engine_stream_rate(MwGameAudio*a,float ratio){
 if(!a||!a->active||!a->stream.ndsp_ready||!a->engine_stream.active||!isfinite(ratio)||ratio<=0||ratio>4)return false;
 float rate=(float)a->engine_stream.sample_rate*ratio;if(!isfinite(rate)||rate<1||rate>192000)return false;
 LightLock_Lock(&a->engine_stream.lock);bool ready=!a->engine_stream.failed&&!a->engine_stream.stop;LightLock_Unlock(&a->engine_stream.lock);
 if(!ready)return false;
 ndspChnSetRate(1,rate);a->engine_stream.rate_ratio=ratio;return true;
}
