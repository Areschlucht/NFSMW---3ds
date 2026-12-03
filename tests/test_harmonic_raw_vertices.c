#include "nfs_scene.h"
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint16_t halfword(const unsigned char *p){return (uint16_t)((unsigned)p[0]|(unsigned)p[1]<<8);}
static double real64(const unsigned char *p)
{uint64_t bits=0;for(unsigned i=0;i<8;i++)bits|=(uint64_t)p[i]<<(8*i);double v;memcpy(&v,&bits,8);return v;}
static uint32_t crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static unsigned char *read_file(const char *path,size_t *size)
{FILE *f=fopen(path,"rb");assert(f&&!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0&&!fseek(f,0,SEEK_SET));unsigned char *p=malloc((size_t)n);assert(p&&fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
int main(int argc,char **argv)
{
    assert(argc==7);size_t raw_size=0,nfm_size=0;unsigned char *raw=read_file(argv[1],&raw_size),*body=read_file(argv[2],&nfm_size);
    NfsScene scene={0};assert(nfs_scene_decode(body,nfm_size,&scene));
    assert(raw_size>=160&&!memcmp(raw,"NHR1",4)&&word(raw+4)==1&&word(raw+8)==raw_size&&word(raw+12)==crc(raw+16,raw_size-16));
    uint32_t nv=word(raw+16),np=word(raw+20),parts=word(raw+32),vertices=word(raw+36);
    assert(nv==scene.vertex_count&&np&&word(raw+24)==256&&word(raw+28)==32&&parts==160&&vertices==160+np*256&&raw_size==vertices+(size_t)nv*32);
    assert(word(raw+40)==word(body+24));for(unsigned i=44;i<64;i++)assert(!raw[i]);
    double center[3]={strtod(argv[3],NULL),strtod(argv[4],NULL),strtod(argv[5],NULL)},half=strtod(argv[6],NULL);assert(isfinite(half)&&half>0);
    for(uint32_t i=0;i<nv;i++){
        const unsigned char *v=raw+vertices+i*32;unsigned part=halfword(v+10);assert(part<np&&!v[9]);
        const unsigned char *p=raw+parts+part*256;assert(memchr(p,0,48));assert(word(p+56)<=4&&word(p+60)<=2);
        double matrix[16];for(unsigned j=0;j<16;j++){matrix[j]=real64(p+128+j*8);assert(isfinite(matrix[j]));}
        assert(matrix[0]==1||matrix[0]==-1);assert(matrix[5]==1||matrix[5]==-1);assert(matrix[10]==1&&matrix[15]==1);
        double source[3],normal[3];
        for(unsigned axis=0;axis<3;axis++){
            source[axis]=(int16_t)halfword(v+axis*2)/2048.;source[axis]=source[axis]*matrix[axis*5]+matrix[12+axis];
            normal[axis]=(int8_t)v[6+axis]/64.;normal[axis]*=matrix[axis*5];
        }
        float actual_position[3]={(float)((source[0]-center[0])/half),(float)((source[2]-center[1])/half),(float)((-source[1]-center[2])/half)};
        float actual_normal[3]={(float)normal[0],(float)normal[2],(float)-normal[1]};
        assert(!memcmp(actual_position,scene.vertices[i].position,sizeof(actual_position)));
        assert(!memcmp(actual_normal,scene.vertices[i].normal,sizeof(actual_normal)));
        assert((halfword(v+30)>>8)==22);assert(word(v+12)||word(v+16)==0xd6d6080a);
    }
    nfs_scene_free(&scene);free(raw);free(body);puts("Raw original harmonic inputs reproduce current native mesh positions/normals PASS");return 0;
}
