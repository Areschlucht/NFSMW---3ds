#include "mw_car_frontend_light_context.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void put(unsigned char *p,unsigned n)
{p[0]=(unsigned char)n;p[1]=(unsigned char)(n>>8);p[2]=(unsigned char)(n>>16);p[3]=(unsigned char)(n>>24);}
static void repair(unsigned char *p)
{unsigned c=~0u;for(unsigned i=16;i<976;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=c>>1^((0u-(c&1u))&0xedb88320u);}put(p+12,~c);}
static void rejected(const unsigned char *p,const MwCarFrontendLightContexts *good)
{MwCarFrontendLightContexts out=*good;assert(!mw_car_frontend_light_contexts_open(&out,p,976));assert(!memcmp(&out,good,sizeof(out)));}
int main(int argc,char **argv)
{
    assert(argc==2);FILE *f=fopen(argv[1],"rb");unsigned char data[976],bad[976];
    assert(f&&fread(data,1,sizeof(data),f)==sizeof(data)&&fgetc(f)==EOF&&!fclose(f));
    MwCarFrontendLightContexts bank={0};assert(mw_car_frontend_light_contexts_open(&bank,data,sizeof(data)));
    for(unsigned n=0;n<sizeof(data);n++){
        MwCarFrontendLightContexts out=bank;assert(!mw_car_frontend_light_contexts_open(&out,data,n));assert(!memcmp(&out,&bank,sizeof(out)));
    }
    MwCarHarmonicContext world;
    for(unsigned garage=1;garage<=5;garage++){
        assert(mw_car_frontend_light_context(&bank,garage,&world)&&world.type==0);
        for(unsigned i=0;i<4;i++)assert(world.eye[i]==0);
        for(unsigned i=0;i<16;i++)if(i>=12||i%4==3)assert(world.direction[i]==0&&world.colour[i]==0);
    }
    MwCarHarmonicContext out;memset(&out,0xa5,sizeof(out));MwCarHarmonicContext saved=out;
    assert(!mw_car_frontend_light_context(&bank,0,&out)&&!memcmp(&out,&saved,sizeof(out)));
    assert(!mw_car_frontend_light_context(&bank,6,&out)&&!memcmp(&out,&saved,sizeof(out)));
    assert(!mw_car_frontend_light_context(&bank,0xffffffffu,&out)&&!memcmp(&out,&saved,sizeof(out)));
    assert(!mw_car_frontend_light_context(NULL,1,&out)&&!mw_car_frontend_light_context(&bank,1,NULL));
    assert(!mw_car_frontend_light_contexts_open(NULL,data,976)&&!mw_car_frontend_light_contexts_open(&bank,NULL,976));
    memcpy(bad,data,976);repair(bad);MwCarFrontendLightContexts repaired={0};assert(mw_car_frontend_light_contexts_open(&repaired,bad,976));
    memcpy(bad,data,976);bad[976-1]=1;rejected(bad,&bank);
    const unsigned offsets[]={16,20,24,28,32,64,96,100,104,108,124,240,256,260,272};
    for(unsigned i=0;i<sizeof(offsets)/sizeof(offsets[0]);i++){
        memcpy(bad,data,976);bad[offsets[i]]^=1;repair(bad);rejected(bad,&bank);
    }
    memcpy(bad,data,976);put(bad+112,0x7fc00000);repair(bad);rejected(bad,&bank);
    memcpy(bad,data,976);put(bad+176,0);put(bad+192,0);put(bad+208,0);repair(bad);rejected(bad,&bank);
    puts("frontend world context: real profile, truncations, source identity, semantic corruption and unchanged failure outputs PASS");return 0;
}
