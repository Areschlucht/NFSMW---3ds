#include "mw_original_visual_frame.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv)
{
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);unsigned char packet[1456];assert(fread(packet,1,sizeof(packet),f)==sizeof(packet));fclose(f);
    MwOriginalVisualLooks looks;MwOriginalVisualLook p;assert(mw_original_visual_looks_open(&looks,packet,sizeof(packet)));assert(mw_original_visual_look_select(&looks,2,0,&p));
    unsigned char table[MW_VISUAL_LOOK_BYTES],black[256],colour[256];assert(mw_original_visual_lookup(&p,false,false,table,sizeof(table)));
    MwOriginalVisualSampler sampler={MW_VISUAL_CLAMP,MW_VISUAL_CLAMP,true};assert(mw_original_visual_response(table,sizeof(table),&sampler,black,colour));
    assert(!mw_original_visual_response(table,sizeof(table),&sampler,table,colour));
    assert(!mw_original_visual_response(table,sizeof(table),&sampler,black,black));
    sampler.wrap_s=(MwOriginalVisualWrap)-1;assert(!mw_original_visual_response(table,sizeof(table),&sampler,black,colour));sampler.wrap_s=MW_VISUAL_CLAMP;
    enum{W=7,H=5,STRIDE=W*4+8,IST=W+3};unsigned char rgba[H*STRIDE],out[H*STRIDE],inplace[H*STRIDE],i8[H*IST];
    memset(rgba,0xee,sizeof(rgba));memset(i8,0xa5,sizeof(i8));memset(out,0xa5,sizeof(out));
    for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++){
        rgba[y*STRIDE+x*4]=(unsigned char)(x*17+y*3);rgba[y*STRIDE+x*4+1]=(unsigned char)(y&1?255:0);rgba[y*STRIDE+x*4+2]=(unsigned char)(255-x*11);rgba[y*STRIDE+x*4+3]=255;
    }
    assert(!mw_original_visual_intensity_copy(rgba,STRIDE,W,H,true,true,i8,IST));for(unsigned i=0;i<sizeof(i8);i++)assert(i8[i]==0xa5);
    assert(!mw_original_visual_intensity_copy(rgba,STRIDE,W,H,false,true,rgba,IST));
    assert(mw_original_visual_intensity_copy(rgba,STRIDE,W,H,false,true,i8,IST));
    for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++){
        unsigned prev=y?y-1:0,next=y+1<H?y+1:y,rgb[3];
        for(unsigned c=0;c<3;c++)rgb[c]=(rgba[prev*STRIDE+x*4+c]*12u+rgba[y*STRIDE+x*4+c]*26u+rgba[next*STRIDE+x*4+c]*12u)/64;
        assert(i8[y*IST+x]==(4096+66*rgb[0]+129*rgb[1]+25*rgb[2]+128)/256);
    }
    for(unsigned y=0;y<H;y++)for(unsigned x=W;x<IST;x++)assert(i8[y*IST+x]==0xa5);
    MwOriginalVisualConstants k;assert(mw_original_visual_constants(&p,&k));
    assert(mw_original_visual_frame(&k,rgba,STRIDE,i8,IST,W,H,black,colour,out,STRIDE));
    memcpy(inplace,rgba,sizeof(rgba));assert(mw_original_visual_frame(&k,inplace,STRIDE,i8,IST,W,H,black,colour,inplace,STRIDE));
    for(unsigned y=0;y<H;y++){
        assert(!memcmp(out+y*STRIDE,inplace+y*STRIDE,W*4));for(unsigned x=W*4;x<STRIDE;x++)assert(out[y*STRIDE+x]==0xa5);
    }
    unsigned char zero=0;assert(!mw_original_visual_frame(&k,rgba,STRIDE,&zero,0,W,H,black,colour,out,STRIDE));
    assert(!mw_original_visual_frame(&k,rgba,STRIDE,i8,IST,W,H,black,colour,rgba+1,STRIDE));
    assert(!mw_original_visual_frame(&k,rgba,STRIDE,i8,IST,W,H,black,colour,out,W*4-1));
    assert(!mw_original_visual_intensity_copy(rgba,STRIDE,0,H,false,true,i8,IST));
    puts("Original visual-frame AAoff copy/filter/response/compositor boundaries PASS");return 0;
}
