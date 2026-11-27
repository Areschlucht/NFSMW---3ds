#include "mw_race_ai.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned char *load(const char *path,size_t *n){
    FILE *f=fopen(path,"rb");assert(f&&!fseek(f,0,SEEK_END));
    long size=ftell(f);assert(size>0);rewind(f);*n=(size_t)size;
    unsigned char *p=malloc(*n);assert(p&&fread(p,1,*n,f)==*n&&!fclose(f));return p;
}
static void put(unsigned char *p,uint32_t n){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(n>>(i*8));}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static void rejected(MwRaceAIPack *out,unsigned char *data,size_t n){
    MwRaceAIPack saved=*out;put(data+12,crc(data+16,n-16));
    assert(!mw_race_ai_pack_open(out,data,n)&&!memcmp(out,&saved,sizeof saved));
}
int main(int argc,char **argv){
    assert(argc==3);size_t legacy_size,size;
    unsigned char *legacy=load(argv[1],&legacy_size),*data=load(argv[2],&size);
    MwRaceAIPack pack;assert(mw_race_ai_pack_open(&pack,legacy,legacy_size));
    assert(pack.event_count==5&&pack.actor_count==7&&!mw_race_ai_has_event(&pack,0xdcb04c3e));
    assert(mw_race_ai_pack_open(&pack,data,size)&&pack.event_count==7&&pack.actor_count==9);
    const uint32_t rivals[]={0xdcb04c3e,0x5a736888};
    for(unsigned i=0;i<2;i++){
        MwRaceAISpec s;assert(mw_race_ai_has_event(&pack,rivals[i]));
        assert(mw_race_ai_spec(&pack,rivals[i],0,&s));
        assert(s.key==0xc67423f1&&!strcmp(s.model,"GTI")&&!strcmp(s.preset,"BL15")&&!s.explicit_spawn);
        assert(!mw_race_ai_spec(&pack,rivals[i],1,&s));
    }
    assert(!mw_race_ai_has_event(&pack,0x8005864a));
    assert(!mw_race_ai_has_event(&pack,0x96b4a884));
    assert(!mw_race_ai_has_event(&pack,0xfb37e4ed));
    assert(!mw_race_ai_has_event(&pack,0)&&!mw_race_ai_has_event(NULL,0xdcb04c3e));
    unsigned char *bad=malloc(size);assert(bad);
    const unsigned offsets[]={16,20,24,28,32,64,96,132,136,140};
    const uint32_t values[]={0,0,0,0,0,0,0,3,4,1};
    for(unsigned i=0;i<sizeof offsets/sizeof *offsets;i++){
        memcpy(bad,data,size);put(bad+offsets[i],values[i]);rejected(&pack,bad,size);
    }
    memcpy(bad,data,size);memcpy(bad+144,bad+128,4);rejected(&pack,bad,size); /* Duplicate event. */
    memcpy(bad,data,size);put(bad+pack.actors_at+20,2);rejected(&pack,bad,size); /* Nonboolean spawn. */
    memcpy(bad,data,size);put(bad+pack.actors_at+12,pack.strings_bytes);rejected(&pack,bad,size);
    memcpy(bad,data,size);bad[pack.strings_at]=1;rejected(&pack,bad,size);
    MwRaceAIPack saved=pack;assert(!mw_race_ai_pack_open(&pack,data,size-1)&&!memcmp(&pack,&saved,sizeof saved));
    free(bad);free(data);free(legacy);
    puts("NRO1 compatibility and NRO2 exact rival assignments, unsupported-source refusal, bounded atomic reader PASS");
    return 0;
}
