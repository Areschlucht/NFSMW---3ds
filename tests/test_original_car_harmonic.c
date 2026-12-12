#include "mw_original_car_harmonic.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float real(const unsigned char *p)
{uint32_t b=word(p);float v;memcpy(&v,&b,4);return v;}
int main(int argc,char **argv)
{
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);unsigned char header[12],record[270];assert(fread(header,1,12,f)==12&&!memcmp(header,"NHQ1",4)&&word(header+8)==270);
    uint32_t count=word(header+4);assert(count&&count<100000);MwCarHarmonicPrepared good={0};MwCarHarmonicVertex sample={0};
    for(uint32_t n=0;n<count;n++){
        assert(fread(record,1,270,f)==270);MwCarHarmonicMaterial m={.key=word(record)};size_t at=4;
        for(unsigned i=0;i<18;i++,at+=4)m.cache[i]=real(record+at);
        MwCarHarmonicContext c={.type=word(record+at)};at+=4;
        for(unsigned i=0;i<16;i++,at+=4)c.colour[i]=real(record+at);
        for(unsigned i=0;i<16;i++,at+=4)c.direction[i]=real(record+at);
        for(unsigned i=0;i<4;i++,at+=4)c.eye[i]=real(record+at);
        MwCarHarmonicParameters p={.alpha_min=real(record+at),.alpha_max=real(record+at+4),.light_scale=real(record+at+8),.specular_scale=real(record+at+12),.specular_scale_ingame=real(record+at+16),.enabled_mask=word(record+at+20),.hack_alpha=!!record[at+24],.in_game=!!record[at+25]};at+=28;
        MwCarHarmonicVertex v;
        for(unsigned i=0;i<3;i++){uint16_t w=(uint16_t)((uint16_t)record[at+i*2]|(uint16_t)record[at+i*2+1]<<8);memcpy(&v.position[i],&w,2);}
        for(unsigned i=0;i<3;i++)memcpy(&v.normal[i],record+at+6+i,1);
        at+=10;assert(at==262);
        MwCarHarmonicPrepared prepared;assert(mw_car_harmonic_prepare(&prepared,&m,&c,&p));MwCarHarmonicChannels actual;
        /* Source objects can be released immediately after preparation. */
        MwCarHarmonicMaterial saved_m=m;MwCarHarmonicContext saved_c=c;memset(&m,0,sizeof(m));memset(&c,0,sizeof(c));
        assert(mw_car_harmonic_vertex(&prepared,&v,&actual)&&!memcmp(&actual,record+at,8));
        good=prepared;sample=v;
        MwCarHarmonicPrepared before=prepared;c=saved_c;m=saved_m;c.type=1;
        assert(!mw_car_harmonic_prepare(&prepared,&m,&c,&p)&&!memcmp(&prepared,&before,sizeof(prepared)));
        c=saved_c;m.cache[0]=NAN;
        assert(!mw_car_harmonic_prepare(&prepared,&m,&c,&p)&&!memcmp(&prepared,&before,sizeof(prepared)));
        m=saved_m;p.enabled_mask=16;
        assert(!mw_car_harmonic_prepare(&prepared,&m,&c,&p)&&!memcmp(&prepared,&before,sizeof(prepared)));
    }
    assert(fgetc(f)==EOF);fclose(f);MwCarHarmonicChannels output,before;memset(&before,0xa5,sizeof(before));output=before;
    good.ready=false;assert(!mw_car_harmonic_vertex(&good,&sample,&output)&&!memcmp(&output,&before,8));
    assert(!mw_car_harmonic_vertex(NULL,&sample,&output));assert(!mw_car_harmonic_vertex(&good,NULL,&output));
    printf("Original harmonic channels: %lu source cases and transactional checks PASS\n",(unsigned long)count);return 0;
}
