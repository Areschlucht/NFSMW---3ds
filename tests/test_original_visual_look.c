#include "mw_original_visual_look.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static void put(unsigned char *p,uint32_t v)
{for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static void repair(unsigned char *p,size_t n){put(p+12,crc(p+16,n-16));}
int main(int argc,char **argv)
{
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);assert(!fseek(f,0,SEEK_END));long length=ftell(f);assert(length==1456);rewind(f);
    size_t bytes=(size_t)length;unsigned char *raw=malloc(bytes),*bad=malloc(bytes);assert(raw&&bad);assert(fread(raw,1,bytes,f)==bytes);fclose(f);
    MwOriginalVisualLooks looks={0},sentinel={0};assert(mw_original_visual_looks_open(&looks,raw,bytes));assert(looks.count==5);
    for(size_t n=0;n<bytes;n++){assert(!mw_original_visual_looks_open(&sentinel,raw,n));assert(!memcmp(&sentinel,&(MwOriginalVisualLooks){0},sizeof(sentinel)));}
    const unsigned offsets[]={4,20,24,28,96+4,96+8,96+256,96+32+4,96+224,96+240};
    for(unsigned i=0;i<sizeof(offsets)/sizeof(offsets[0]);i++){
        memcpy(bad,raw,bytes);put(bad+offsets[i],0x7fc00000);repair(bad,bytes);assert(!mw_original_visual_looks_open(&sentinel,bad,bytes));
    }
    memcpy(bad,raw,bytes);memcpy(bad+96+272,bad+96,272);repair(bad,bytes);assert(!mw_original_visual_looks_open(&sentinel,bad,bytes));
    unsigned char table[MW_VISUAL_LOOK_BYTES];MwOriginalVisualLook p;
    assert(mw_original_visual_look_select(&looks,2,0,&p)&&!strcmp(p.name,"default"));
    assert(mw_original_visual_lookup(&p,false,false,table,sizeof(table)));
    assert(table[0]==0&&table[3]==0);MwOriginalVisualConstants constants;assert(mw_original_visual_constants(&p,&constants));
    assert(constants.desaturation[0]==159&&constants.tint[0]==220&&constants.tint[1]==249&&constants.tint[2]==19&&constants.tint[3]==0);
    for(unsigned i=0;i<4;i++)assert(constants.glow[i]==50);
    assert(mw_original_visual_look_select(&looks,2,1,&p)&&!strcmp(p.name,"sunset"));
    assert(mw_original_visual_look_select(&looks,1,0,&p)&&!strcmp(p.name,"copcam"));
    MwOriginalVisualLook old=p;assert(!mw_original_visual_look_select(&looks,0,0,&p)&&!memcmp(&old,&p,sizeof(p)));
    assert(!mw_original_visual_look_get(&looks,5,&p)&&!memcmp(&old,&p,sizeof(p)));
    assert(!mw_original_visual_lookup(&p,false,false,table,sizeof(table)-1));
    assert(!mw_original_visual_lookup(&p,false,false,&p,MW_VISUAL_LOOK_BYTES));
    memset(table,0xa5,sizeof(table));p.black_curve[1]=NAN;assert(!mw_original_visual_lookup(&p,false,false,table,sizeof(table)));
    for(unsigned i=0;i<sizeof(table);i++)assert(table[i]==0xa5);
    float result=123;assert(!mw_original_visual_curve(p.black_curve,.5f,&result)&&result==123);
    p=old;assert(!mw_original_visual_curve(p.black_curve,NAN,&result)&&result==123);
    assert(!mw_original_visual_curve(NULL,.5f,&result));assert(!mw_original_visual_curve(p.black_curve,.5f,NULL));
    assert(mw_original_visual_lookup(&p,true,true,table,sizeof(table)));for(unsigned i=0;i<sizeof(table);i++)assert(!table[i]);
    MwOriginalVisualTexels t={{0},{0},{0},{0}};unsigned char pixel[4];assert(mw_original_visual_combine(&constants,&t,pixel));for(unsigned i=0;i<4;i++)assert(!pixel[i]);
    assert(!mw_original_visual_combine(NULL,&t,pixel));assert(!mw_original_visual_combine(&constants,NULL,pixel));assert(!mw_original_visual_combine(&constants,&t,NULL));
    free(bad);free(raw);puts("Original visual look admission/arithmetic boundaries PASS");return 0;
}
