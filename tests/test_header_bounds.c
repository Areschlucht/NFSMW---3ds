#include "mw_header_bounds.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put(unsigned char *p,uint32_t w)
{for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(w>>(8*i));}
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
int main(int argc,char **argv)
{
    assert(argc==6);unsigned models=0;
    for(int fno=1;fno<argc;fno++){
        FILE *f=fopen(argv[fno],"rb");assert(f&&!fseek(f,0,SEEK_END));long end=ftell(f);assert(end>128&&end<20609&&!fseek(f,0,SEEK_SET));
        size_t bytes=(size_t)end;unsigned char *raw=malloc(bytes),*bad=malloc(bytes);assert(raw&&bad);
        assert(fread(raw,1,bytes,f)==bytes&&!fclose(f));uint32_t scene_crc=word(raw+16);
        MwHeaderBounds bounds={0};assert(mw_header_bounds_open(&bounds,raw,bytes,scene_crc));
        assert(bounds.count>=16&&bounds.count<=24&&bounds.scene_crc==scene_crc);
        for(unsigned a=0;a<3;a++)assert(bounds.minimum_source[a]<bounds.maximum_source[a]);
        MwHeaderBounds saved;memcpy(&saved,&bounds,sizeof(saved));
        for(size_t n=0;n<bytes;n++)assert(!mw_header_bounds_open(&bounds,raw,n,scene_crc)&&!memcmp(&bounds,&saved,sizeof(saved)));
        assert(!mw_header_bounds_open(&bounds,raw,bytes,scene_crc^1u));
        assert(!mw_header_bounds_open(NULL,raw,bytes,scene_crc)&&!mw_header_bounds_open(&bounds,NULL,bytes,scene_crc));
        const unsigned offsets[]={4,8,20,24,28,32,120,124,128,128+64,128+68,128+72,128+76,128+80,128+92,128+136,128+140,128+144};
        const uint32_t values[]={2,1,129,164,0,0x7fc00000,84,0,0,0xffffffff,0,0,1,0x7fc00000,0xff800000,0,2,1};
        for(unsigned i=0;i<sizeof(offsets)/sizeof(offsets[0]);i++){
            memcpy(bad,raw,bytes);put(bad+offsets[i],values[i]);put(bad+12,crc(bad+16,bytes-16));
            assert(!mw_header_bounds_open(&bounds,bad,bytes,scene_crc)&&!memcmp(&bounds,&saved,sizeof(saved)));
        }
        memcpy(bad,raw,bytes);memcpy(bad+128+160,bad+128,64);put(bad+12,crc(bad+16,bytes-16));
        assert(!mw_header_bounds_open(&bounds,bad,bytes,scene_crc));
        memcpy(bad,raw,bytes);bad[bytes-1]^=1;assert(!mw_header_bounds_open(&bounds,bad,bytes,scene_crc));
        if(fno==1)assert(bounds.flags==3);else assert(bounds.flags==1);
        free(bad);free(raw);models++;
    }
    assert(models==5);puts("source header bounds: five models, scene identity and transactional corruptions PASS");return 0;
}
