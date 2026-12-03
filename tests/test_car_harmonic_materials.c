#include "mw_car_harmonic_materials.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void put(unsigned char*p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static uint32_t crc(const unsigned char*p,size_t n){uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static void check_bad(unsigned char*p,size_t n){put(p+12,crc(p+16,n-16));MwCarHarmonicMaterials sentinel={0},m=sentinel;assert(!mw_car_harmonic_materials_open(&m,p,n));assert(!memcmp(&m,&sentinel,sizeof m));}
int main(int argc,char**argv){
 assert(argc==2);FILE*f=fopen(argv[1],"rb");assert(f);assert(!fseek(f,0,SEEK_END));long len=ftell(f);assert(len==20064);rewind(f);size_t n=(size_t)len;unsigned char*p=malloc(n),*q=malloc(n);assert(p&&q);assert(fread(p,1,n,f)==n);fclose(f);
 MwCarHarmonicMaterials m;assert(mw_car_harmonic_materials_open(&m,p,n));assert(m.count==156);
 for(uint32_t i=0;i<m.count;i++){MwCarHarmonicMaterialRow a,b;assert(mw_car_harmonic_materials_get(&m,i,&a));assert(mw_car_harmonic_materials_find(&m,a.material.key,&b));assert(!memcmp(&a.material,&b.material,sizeof a.material));assert(!memcmp(a.state,b.state,sizeof a.state));assert(!strcmp(a.name,b.name));}
 MwCarHarmonicMaterialRow sentinel={0},out=sentinel;assert(!mw_car_harmonic_materials_get(&m,156,&out));assert(!mw_car_harmonic_materials_find(&m,0,&out));assert(!memcmp(&out,&sentinel,sizeof out));assert(!mw_car_harmonic_materials_open(NULL,p,n));assert(!mw_car_harmonic_materials_open(&m,NULL,n));assert(!mw_car_harmonic_materials_open(&m,p,n-1));
 memcpy(q,p,n);q[96+4]='!';check_bad(q,n);
 memcpy(q,p,n);memcpy(q+96+128,q+96,4);check_bad(q,n);
 memcpy(q,p,n);memcpy(q+96+128+4,q+96+4,32);check_bad(q,n);
 memcpy(q,p,n);put(q+96+36,0x7fc00000);check_bad(q,n);
 memcpy(q,p,n);q[96+124]=1;check_bad(q,n);
 memcpy(q,p,n);q[32]^=1;assert(!mw_car_harmonic_materials_open(&m,q,n));
 free(p);free(q);puts("156 source material records and malformed packet admission passed");return 0;
}
