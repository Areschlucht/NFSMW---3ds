#include "mw_engine_mix.h"
#include "mw_ginsu_audio.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void preview(const char *dir,const MwGinsuBinding *b,MwEngineMix m)
{
    char path[512];
    snprintf(path,sizeof path,"%s/%s",dir,b->accel);
    MwGinsuAudio engine={0};
    assert(mw_ginsu_audio_open(&engine,path,NULL));
    assert(mw_ginsu_audio_calibrate(&engine,b->minimum_rpm,b->maximum_rpm));
    fprintf(stderr,"BMW probe rate %u Hz\n",engine.bank.rate);
    for(unsigned i=0;i<engine.bank.rate*7;i+=512){
        float t=(float)i/engine.bank.rate;
        float load=t<1 || t>=4 ? 0 : 1;
        float rpm=t<1 ? 1500 : t<4 ? 1500+1600*(t-1) : 6300-1500*(t-4);
        int16_t pcm[512];
        assert(mw_ginsu_audio_render(&engine,pcm,512,rpm,load));
        mw_engine_mix_packet(&m,pcm,512,rpm,load);
        assert(fwrite(pcm,2,512,stdout)==512);
    }
    mw_ginsu_audio_close(&engine);
}

int main(int argc,char **argv)
{
    assert(argc==2);
    char path[512];
    snprintf(path,sizeof path,"%s/bindings.ngb",argv[1]);
    FILE *f=fopen(path,"rb");
    unsigned char data[65536];
    assert(f);
    size_t bytes=fread(data,1,sizeof data,f);
    assert(feof(f) && !fclose(f));
    MwGinsuBindings banks;
    assert(mw_ginsu_bindings_open(&banks,data,bytes) && banks.count==103);
    unsigned tested=0;
    for(unsigned i=0;i<banks.count;++i){
        MwGinsuBinding b;
        MwEngineMix mix;
        assert(mw_ginsu_binding_get(&banks,i,&b) && mw_engine_mix_init(&mix,&b));
        if(!strcmp(b.profile,"bmwm3gtre46")){preview(argv[1],&b,mix);++tested;}
        for(unsigned j=0;j<40;++j){
            int16_t pcm[512];
            for(unsigned k=0;k<512;++k)pcm[k]=k%2?32767:-32768;
            float prior=mix.gain;
            mw_engine_mix_packet(&mix,pcm,512,2000+j*180,j<20?1:0);
            assert(mix.gain>=0 && mix.gain<=1 && fabsf(prior-mix.gain)<.214f);
            for(unsigned k=0;k<512;++k)assert(k%2?pcm[k]>=0:pcm[k]<=0);
            if(j==19)assert(fabsf(mix.gain-mix.volume*mix.profile.high)<.00001f);
        }
        float lift=mix.profile.lift>0?mix.profile.lift:mix.profile.low;
        assert(fabsf(mix.gain-mix.volume*lift)<.00001f);
        b.engineaudio_key=0;
        assert(!mw_engine_mix_init(&mix,&b));
    }
    assert(tested==1);
    fprintf(stderr,"103 bindings passed\n");
}
