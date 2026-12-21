#include "mw_beginning_audio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool render_engine(void *context,int16_t *pcm,unsigned frames,float rpm,float load)
{
    MwBeginningAudio *a=context;
    if(!mw_ginsu_audio_render(&a->engine,pcm,frames,rpm,load))return false;
    mw_engine_mix_packet(&a->mix,pcm,frames,rpm,load);
    return true;
}

void mw_beginning_audio_close(MwBeginningAudio *a)
{
    if(!a)return;
    if(a->owner)mw_game_audio_engine_stream_stop(a->owner);
    mw_ginsu_audio_close(&a->engine);
    memset(a,0,sizeof(*a));
}
bool mw_beginning_audio_bind(MwBeginningAudio *a,MwGameAudio *owner,const char *directory,uint32_t key)
{
    if(!a)return false;
    mw_beginning_audio_close(a);
    if(!owner||!owner->active||!owner->stream.ndsp_ready||owner->stream.failed||!directory||!key)return false;
    char path[512];int length=snprintf(path,sizeof(path),"%s/bindings.ngb",directory);
    if(length<0||(size_t)length>=sizeof(path))return false;
    FILE *f=fopen(path,"rb");if(!f)return false;
    unsigned char *bytes=NULL;long size=0;MwGinsuBindings bindings={0};MwGinsuBinding selected={0};unsigned matches=0;
    bool ok=!fseek(f,0,SEEK_END)&&(size=ftell(f))>=288&&size<=96+256*192&&!fseek(f,0,SEEK_SET);
    if(ok){bytes=malloc((size_t)size);ok=bytes&&fread(bytes,1,(size_t)size,f)==(size_t)size&&mw_ginsu_bindings_open(&bindings,bytes,(size_t)size);}
    fclose(f);
    if(ok)for(uint32_t i=0;i<bindings.count;i++){
        MwGinsuBinding row;if(!mw_ginsu_binding_get(&bindings,i,&row)){ok=false;break;}
        if(row.physical_key==key){selected=row;++matches;}
    }
    if(ok)ok=matches==1&&(selected.flags&5)==5&&mw_engine_mix_init(&a->mix,&selected);
    if(ok){
        length=snprintf(path,sizeof(path),"%s/%s",directory,selected.accel);
        ok=length>=0&&(size_t)length<sizeof(path)&&mw_ginsu_audio_open(&a->engine,path,NULL)&&
            mw_ginsu_audio_calibrate(&a->engine,selected.minimum_rpm,selected.maximum_rpm);
    }
    free(bytes);
    if(ok){a->owner=owner;ok=mw_game_audio_engine_stream_start(owner,a->engine.bank.rate,render_engine,a);}
    if(!ok){mw_beginning_audio_close(a);return false;}
    a->physical_key=key;a->active=true;return true;
}
bool mw_beginning_audio_input(MwBeginningAudio *a,float rpm,float throttle,bool enabled)
{
    if(!a||!a->active||!a->owner)return false;
    if(!enabled)return mw_game_audio_engine_stream_input(a->owner,0,0,false);
    if(!isfinite(rpm)||rpm<=0||!isfinite(throttle)||throttle<0||throttle>1){
        mw_game_audio_engine_stream_input(a->owner,0,0,false);return false;
    }
    float grain,pitch;
    if(!mw_ginsu_audio_frequency(&a->engine,rpm,&grain,&pitch)){
        mw_game_audio_engine_stream_input(a->owner,0,0,false);return false;
    }
    return mw_game_audio_engine_stream_rate(a->owner,pitch)&&mw_game_audio_engine_stream_input(a->owner,rpm,throttle,true);
}
