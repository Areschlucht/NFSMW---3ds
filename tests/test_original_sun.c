#include "mw_original_sun.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void put(unsigned char *p,uint32_t w)
{for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(w>>(8*i));}
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
int main(int argc,char **argv)
{
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);
    assert(!fseek(f,0,SEEK_END));long end=ftell(f);assert(end==416&&!fseek(f,0,SEEK_SET));
    size_t bytes=(size_t)end;unsigned char *raw=malloc(bytes),*bad=malloc(bytes);assert(raw&&bad);
    assert(fread(raw,1,bytes,f)==bytes&&!fclose(f));MwOriginalSun sun={0};
    assert(mw_original_sun_open(&sun,raw,bytes)&&sun.count==5);
    MwOriginalSun saved=sun;
    for(size_t n=0;n<bytes;n++)assert(!mw_original_sun_open(&sun,raw,n)&&!memcmp(&sun,&saved,sizeof(sun)));
    assert(!mw_original_sun_open(NULL,raw,bytes)&&!mw_original_sun_open(&sun,NULL,bytes));
    MwOriginalSunProfile p={0};assert(mw_original_sun_find(&sun,0x6bf26c37,&p));
    assert(!strcmp(p.name,"MIDDAY")&&p.shadow_position[0]==5300&&p.shadow_position[1]==-3550&&p.shadow_position[2]==3000);
    float direction[3]={9,8,7},unchanged[3];memcpy(unchanged,direction,sizeof(direction));float invalid[3]={NAN,0,0};
    assert(!mw_original_sun_shadow_direction(NULL,p.position,direction));
    assert(!mw_original_sun_shadow_direction(&p,NULL,direction));
    assert(!mw_original_sun_shadow_direction(&p,invalid,direction));
    assert(!memcmp(direction,unchanged,sizeof(direction)));
    assert(mw_original_sun_shadow_direction(&p,p.shadow_position,direction));
    assert(direction[0]==1&&direction[1]==0&&direction[2]==0);
    MwOriginalSunProfile prior=p;assert(!mw_original_sun_get(&sun,5,&p)&&!memcmp(&p,&prior,sizeof(p)));
    assert(!mw_original_sun_find(&sun,1,&p)&&!memcmp(&p,&prior,sizeof(p)));
    const unsigned offsets[]={4,8,16,20,24,28,96+4,96+8,96+32,96+56};
    const uint32_t values[]={2,417,65,68,1,1,3,0,0x7fc00000,1};
    for(unsigned i=0;i<sizeof(offsets)/sizeof(offsets[0]);i++){
        memcpy(bad,raw,bytes);put(bad+offsets[i],values[i]);put(bad+12,crc(bad+16,bytes-16));
        assert(!mw_original_sun_open(&sun,bad,bytes)&&!memcmp(&sun,&saved,sizeof(sun)));
    }
    memcpy(bad,raw,bytes);memcpy(bad+96+64,bad+96,64);put(bad+12,crc(bad+16,bytes-16));
    assert(!mw_original_sun_open(&sun,bad,bytes));
    memcpy(bad,raw,bytes);bad[bytes-1]^=1;assert(!mw_original_sun_open(&sun,bad,bytes));
    free(bad);free(raw);puts("source sun packet and transactional rejection PASS");return 0;
}
