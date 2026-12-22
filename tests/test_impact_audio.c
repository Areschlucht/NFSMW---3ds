#include "mw_impact_audio.h"
#include "mw_impact_contact.h"
#include "mw_impact_levels.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* Offline preview of the samples, rates, delays and panning actually
   submitted to the mock NDSP channels. Two seconds per scripted hit. */
static void listen(const MwImpactAudio *a,FILE *out)
{
    static float stereo[64056][2];
    memset(stereo,0,sizeof stereo);
    for(unsigned i=0;i<MW_IMPACT_VOICES;++i){
        const MwImpactVoice *v=&a->voice[i];
        if(!v->sound.nsamples)continue;
        const int16_t *pcm=v->sound.data_vaddr;
        double step=mock_game_audio_rate(i+11)/32028.;
        for(unsigned t=0;t<64056;++t){
            double pos=t*step-v->delay.nsamples;
            if(pos<0)continue;
            unsigned n=(unsigned)pos;
            if(n+1>=v->sound.nsamples)break;
            float sample=pcm[n]+(pcm[n+1]-pcm[n])*(pos-n);
            for(unsigned k=0;k<2;++k)stereo[t][k]+=sample*mock_game_audio_gain(i+11,k);
        }
    }
    float peak=0;
    for(unsigned t=0;t<64056;++t)for(unsigned k=0;k<2;++k){
        float x=stereo[t][k];
        peak=fmaxf(peak,fabsf(x));
        int16_t y=(int16_t)fmaxf(-32768,fminf(32767,x));
        if(out)assert(fwrite(&y,sizeof y,1,out)==1);
    }
    assert(peak>0 && peak<32768);
    printf("Preview peak %.1f\n",peak);
}

int main(int argc,char **argv)
{
    assert((argc==3||argc==4) && !ndspInit());
    FILE *out=argc==4?fopen(argv[3],"wb"):NULL;
    assert(argc==3||out);
    MwImpactAudio a={0};
    assert(!mw_impact_open(&a,argv[2]));
    assert(mw_impact_open(&a,argv[1]));
    assert(!mw_impact_play(&a,608,1) && !mw_impact_play(&a,0,NAN));
    /* Exercise the contact, selector and queue path with both ownership orders. */
    const float forward[3]={0,0,1};
    MwImpactContact hit={0};
    MwBodyWorldEvent wall={.object_a=7,.type_flags=0x40000000u,
        .normal={0,0,-1},.closing_velocity={0,0,10},.impulse_a=30};
    mw_impact_event(&hit,&wall,8,forward);
    assert(!hit.magnitude);
    mw_impact_event(&hit,&wall,7,forward);
    assert(!hit.car && !hit.side && hit.magnitude>.99f);
    mw_impact_observe(&hit,true,false,4,2,0);
    assert(!hit.car);
    float gain;
    unsigned event=mw_impact_select(hit.car,hit.side,hit.magnitude,1,&gain);
    assert(event==54 && mw_impact_play(&a,event,gain) && a.pending);
    listen(&a,out);
    mw_impact_silence(&a);
    assert(!a.pending);
    MwBodyWorldEvent car={.object_a=8,.object_b=7,.type_flags=0x20000000u,
        .normal={1,0,0},.closing_velocity={10,0,0},.impulse_b=15.5f};
    hit=(MwImpactContact){0};
    mw_impact_event(&hit,&car,7,forward);
    assert(!hit.magnitude);
    car.object_a_surface=0x99da6531u;
    mw_impact_event(&hit,&car,7,forward);
    assert(hit.car && hit.side);
    event=mw_impact_select(hit.car,hit.side,hit.magnitude,2,&gain);
    assert(event==30 && mw_impact_play(&a,event,gain));
    listen(&a,out);
    if(out)assert(!fclose(out));
    mw_impact_silence(&a);
    unsigned count=0;
    for(unsigned event=0;event<608;++event){
        assert(mw_impact_play(&a,event,.75f));
        unsigned layers=0;
        for(unsigned i=0;i<MW_IMPACT_VOICES;++i){
            MwImpactVoice *v=&a.voice[i];
            unsigned queued=mock_game_audio_queued(i+11);
            if(!queued)continue;
            assert(queued==1+(unsigned)(v->delay.nsamples!=0));
            assert(v->sound.nsamples && v->sound.nsamples<=32088);
            if(event==0 && !i){
                float rate=mock_game_audio_rate(11);
                assert(fabsf(v->delay.nsamples-.1f*rate)<1);
                mock_game_audio_advance(11,v->delay.nsamples);
                assert(mock_game_audio_queued(11)==1);
            }
            ++layers;
        }
        assert(layers>0 && layers<=13);
        count+=layers;
        mw_impact_silence(&a);
    }
    assert(count==3523);
    for(unsigned i=0;i<100;++i)assert(mw_impact_play(&a,i,1));
    mw_impact_close(&a);
    for(int i=11;i<24;++i)assert(!mock_game_audio_queued(i));
    assert(!a.pcm && !a.data);
    ndspExit();
    puts("608 events, 3523 queued layers, offsets, overlap and shutdown passed");
}
