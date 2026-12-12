#include "mw_original_car_light_directions.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static void put(unsigned char *p,uint32_t v)
{for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
int main(int argc,char **argv)
{
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);unsigned char raw[352],bad[352];assert(fread(raw,1,352,f)==352&&fgetc(f)==EOF);fclose(f);
    MwOriginalCarLightDirections view={0};assert(mw_original_car_light_directions_open(&view,raw,352)&&view.count==2);
    for(unsigned i=0;i<352;i++){MwOriginalCarLightDirections out={0};assert(!mw_original_car_light_directions_open(&out,raw,i));}
    MwOriginalCarLightDirectionProfile day,sunset;assert(mw_original_car_light_directions_find(&view,0x6bf26c37,&day));assert(mw_original_car_light_directions_find(&view,0x7ad04221,&sunset));
    assert(!strcmp(day.name,"MIDDAY")&&!strcmp(sunset.name,"SUNSET"));assert(memcmp(day.direction,sunset.direction,sizeof(day.direction)));
    assert(day.colour[0][0]>1&&day.colour[0][2]>1);assert(!memcmp(day.colour,sunset.colour,sizeof(day.colour)));
    assert(!mw_original_car_light_directions_get(&view,2,&day));assert(!mw_original_car_light_directions_find(&view,1,&day));
    for(unsigned scenario=0;scenario<5;scenario++){
        memcpy(bad,raw,352);
        if(scenario==0)put(bad+96+32,0x7fc00000);
        if(scenario==1)memset(bad+96+44,0,12);
        if(scenario==2)put(bad+96+92,0x3f800000);
        if(scenario==3)memcpy(bad+96+128,bad+96,128);
        if(scenario==4)bad[96+8]='Q';
        put(bad+12,crc(bad+16,336));MwOriginalCarLightDirections out={(const unsigned char *)1,2,3},before=out;
        assert(!mw_original_car_light_directions_open(&out,bad,352));assert(!memcmp(&out,&before,sizeof(out)));
    }
    puts("Original sun-relative car direction packet PASS");return 0;
}
