#include "mw_impact_audio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Channels 0..10 belong to the existing music, engine, effects and speech. */
enum { FIRST=11, RATE=32028, SAMPLE_TABLE=609*2, LAYERS=SAMPLE_TABLE+172*4,
       PCM=LAYERS+3523*16, SIZE=PCM+1202990*2, SLOT=32096, SILENCE=80000 };

static uint32_t half(const unsigned char *p){return p[0]+((uint32_t)p[1]<<8);}
static uint32_t word(const unsigned char *p){return half(p)+(half(p+2)<<16);}

static uint32_t checksum(const unsigned char *p)
{
    uint32_t table[256];
    for(unsigned i=0;i<256;++i){
        uint32_t c=i;
        for(unsigned j=0;j<8;++j)c=(c>>1)^(0xedb88320u&-(c&1u));
        table[i]=c;
    }
    uint32_t c=~0u;
    for(unsigned i=0;i<SIZE;++i)c=(c>>8)^table[(c^p[i])&255];
    return ~c;
}

bool mw_impact_open(MwImpactAudio *a,const char *path)
{
    if(!a||a->data||!path)return false;
    FILE *f=fopen(path,"rb");
    if(!f)return false;
    unsigned char header[12], *data=NULL;
    bool ok=fread(header,1,12,f)==12 && !memcmp(header,"NIP1",4) &&
        word(header+4)==SIZE && word(header+8)==2785709981u;
    if(ok)data=malloc(SIZE);
    ok=data && fread(data,1,SIZE,f)==SIZE && fgetc(f)==EOF && !ferror(f)
        && checksum(data)==word(header+8);
    fclose(f);
    if(!ok){free(data);return false;}
    int16_t *pcm=linearAlloc((SILENCE+SLOT*MW_IMPACT_VOICES)*sizeof(*pcm));
    if(!pcm){free(data);return false;}
    memset(pcm,0,SILENCE*2);
    DSP_FlushDataCache(pcm,SILENCE*2);
    a->pcm=pcm;
    a->data=data;
    a->seed=(uint32_t)osGetTime();
    return true;
}

void mw_impact_silence(MwImpactAudio *a)
{
    if(!a||!a->pending)return;
    for(unsigned i=0;i<MW_IMPACT_VOICES;++i)ndspChnWaveBufClear(FIRST+i);
    memset(a->voice,0,sizeof a->voice);
    a->pending=false;
}

void mw_impact_close(MwImpactAudio *a)
{
    if(!a)return;
    mw_impact_silence(a);
    if(a->pcm)linearFree(a->pcm);
    free(a->data);
    memset(a,0,sizeof *a);
}

static unsigned variation(MwImpactAudio *a,unsigned range)
{
    if(!range)return 0;
    a->seed=a->seed*1664525u+1013904223u;
    return (a->seed>>8)%range;
}

/* Reserve all layers of this event before reusing a channel within it.
   Prefer an idle channel, then the oldest equally low-priority sound. */
static unsigned choose(const MwImpactAudio *a,unsigned reserved)
{
    unsigned best=MW_IMPACT_VOICES;
    for(unsigned i=0;i<MW_IMPACT_VOICES;++i){
        if(reserved&(1u<<i))continue;
        const MwImpactVoice *v=&a->voice[i];
        if(v->sound.status!=NDSP_WBUF_QUEUED&&v->sound.status!=NDSP_WBUF_PLAYING)return i;
        if(best==MW_IMPACT_VOICES || v->priority<a->voice[best].priority ||
           (v->priority==a->voice[best].priority && v->serial<a->voice[best].serial))best=i;
    }
    return best;
}

bool mw_impact_play(MwImpactAudio *a,unsigned event,float gain)
{
    if(!a||!a->data||event>=608||!isfinite(gain)||gain<=0||gain>1)return false;
    unsigned first=half(a->data+2*event), end=half(a->data+2*event+2);
    if(end<=first||end>3523||end-first>MW_IMPACT_VOICES)return false;
    unsigned used=0;
    for(unsigned i=first;i<end;++i){
        const unsigned char *layer=a->data+LAYERS+16*i;
        if(layer[0]>=171)return false;
        const unsigned char *indices=a->data+SAMPLE_TABLE+4*layer[0];
        unsigned start=word(indices),stop=word(indices+4);
        if(stop<=start||stop>1202990||stop-start>SLOT)return false;
        int volume=(int)half(layer+2)-(int)variation(a,half(layer+10));
        int pitch=(int)half(layer+4)-(int)variation(a,abs((int16_t)half(layer+12)));
        if(volume<=0||pitch<=0)continue;
        float rate=RATE*(pitch/4096.f);
        unsigned delay=(unsigned)(rate*half(layer+6)*.001f+.5f);
        if(delay>SILENCE)return false;
        unsigned slot=choose(a,used);
        if(slot>=MW_IMPACT_VOICES)return false;
        used|=1u<<slot;
        int channel=FIRST+(int)slot;
        MwImpactVoice *v=&a->voice[slot];
        ndspChnWaveBufClear(channel);
        ndspChnReset(channel);
        memset(v,0,sizeof *v);
        int16_t *samples=a->pcm+SILENCE+SLOT*slot;
        memcpy(samples,a->data+PCM+start*2,(stop-start)*2);
        DSP_FlushDataCache(samples,(stop-start)*2);
        v->serial=++a->serial;
        v->priority=layer[14];
        ndspChnSetFormat(channel,NDSP_FORMAT_MONO_PCM16);
        ndspChnSetInterp(channel,NDSP_INTERP_LINEAR);
        ndspChnSetRate(channel,rate);
        float pan=sinf(half(layer+8)*(6.28318530718f/65536.f));
        /* Reserve 6 dB for overlapping layers before DSP summation. */
        float level=.5f*gain*volume/32768.f;
        float mix[12]={level*(1-fmaxf(0,pan)),level*(1+fminf(0,pan))};
        ndspChnSetMix(channel,mix);
        if(delay){
            v->delay.data_vaddr=a->pcm;
            v->delay.nsamples=delay;
            ndspChnWaveBufAdd(channel,&v->delay);
        }
        v->sound.data_vaddr=samples;
        v->sound.nsamples=stop-start;
        ndspChnWaveBufAdd(channel,&v->sound);
        a->pending=true;
    }
    return used!=0;
}
