#include "mw_original_car_lights.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static void put(unsigned char *p,uint32_t v)
{for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static void check_bad(unsigned char *p,size_t n)
{
    put(p+12,crc(p+16,n-16));MwOriginalCarLightRigs sentinel={(const unsigned char *)1,2,3},out=sentinel;
    assert(!mw_original_car_lights_open(&out,p,n));assert(!memcmp(&out,&sentinel,sizeof(out)));
}
int main(int argc,char **argv)
{
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);assert(!fseek(f,0,SEEK_END));long len=ftell(f);assert(len==2208);rewind(f);
    size_t n=(size_t)len;unsigned char *p=malloc(n),*bad=malloc(n);assert(p&&bad&&fread(p,1,n,f)==n);fclose(f);
    MwOriginalCarLightRigs rigs={0};assert(mw_original_car_lights_open(&rigs,p,n));assert(rigs.count==12);
    for(size_t i=0;i<n;i++){MwOriginalCarLightRigs out={0};assert(!mw_original_car_lights_open(&out,p,i));}
    MwOriginalCarLightRig car={0};assert(mw_original_car_lights_find(&rigs,"CarsInGame",&car));assert(car.source_address==0x8046134c);
    for(unsigned i=1;i<4;i++)assert(car.lights[i].mode==2);
    assert(car.lights[1].theta==0&&car.lights[1].phi==350&&car.lights[1].scale==1.5f);
    assert(!mw_original_car_lights_find(&rigs,"Invented",&car));assert(!mw_original_car_lights_get(&rigs,12,&car));
    for(unsigned i=0;i<rigs.count;i++){MwOriginalCarLightRig row={0};float colours[12];assert(mw_original_car_lights_get(&rigs,i,&row));assert(mw_original_car_light_colours(&row,colours));for(unsigned k=0;k<12;k++)assert(isfinite(colours[k]));}
    float out[12],before[12];for(unsigned i=0;i<12;i++)out[i]=before[i]=123.f;
    car.lights[2].scale=NAN;assert(!mw_original_car_light_colours(&car,out));assert(!memcmp(out,before,sizeof(out)));
    assert(!mw_original_car_light_colours(NULL,out));assert(!mw_original_car_light_colours(&car,NULL));
    memcpy(bad,p,n);put(bad+96+44,5);check_bad(bad,n);
    memcpy(bad,p,n);put(bad+96+44+4,0x7fc00000);check_bad(bad,n);
    memcpy(bad,p,n);put(bad+96+172,5);check_bad(bad,n);
    memcpy(bad,p,n);memcpy(bad+96+176,bad+96,176);check_bad(bad,n);
    memcpy(bad,p,n);memset(bad+96+8,'A',32);check_bad(bad,n);
    memcpy(bad,p,n);bad[n-1]^=1;MwOriginalCarLightRigs invalid={0};assert(!mw_original_car_lights_open(&invalid,bad,n));
    free(p);free(bad);puts("Original car light rig parser and colour lifetime checks PASS");return 0;
}
