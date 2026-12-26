#include "rockport_lamps.h"
#include <assert.h>
#include <stdio.h>

int main(int argc,char **argv)
{
    LampHeader sample={"NLT1",123,{{8,8}}},out;
    size_t size=sizeof(sample)+256;
    assert(lamp_header(&out,&sample,size,123));
    assert(!lamp_header(&out,&sample,size,124));
    assert(!lamp_header(&out,&sample,size-1,123));
    assert(!lamp_header(&out,&sample,size+1,123));
    assert(!lamp_header(&out,&sample,31,123));
    sample.sizes[0].width=9;
    assert(!lamp_header(&out,&sample,size+32,123));
    assert(lamp_slot(0,false)==LAMP_COUNT);
    assert(lamp_slot(0xa7e6ea53,true)==LAMP_HEAD);
    assert(lamp_slot(0xa532fc46,false)==LAMP_HEAD);
    assert(lamp_slot(0xf68ef19f,false)==LAMP_HEAD_GLASS);
    assert(lamp_slot(0x000bcbbf,true)==LAMP_BRAKE_GLASS);
    assert(lamp_slot(0x01f40b32,false)==LAMP_TAIL_GLASS);
    uint32_t rear[]={0xd947f346,0x02b52399,0x3617dcfc};
    for(unsigned i=0;i<3;i++){
        assert(lamp_lighting(lamp_slot(rear[i],false),true)==LAMP_DIM);
        assert(lamp_lighting(lamp_slot(rear[i],true),true)==LAMP_BRIGHT);
        assert(lamp_slot(rear[i],false)==LAMP_TAIL);
        assert(lamp_lighting(lamp_slot(rear[i],true),false)==LAMP_NORMAL);
    }
    assert(lamp_decelerating(20,19,.1f));
    assert(!lamp_decelerating(20,19.9f,.1f));
    assert(!lamp_decelerating(20,21,.1f));
    for(int i=2;i<argc && !strcmp(argv[1],"--banks");i++){
        FILE *f=fopen(argv[i],"rb");
        assert(f && fread(&sample,1,sizeof(sample),f)==sizeof(sample));
        assert(!fseek(f,0,SEEK_END));
        assert(lamp_header(&out,&sample,ftell(f),sample.body_crc));
        assert(out.sizes[LAMP_TAIL].width && out.sizes[LAMP_BRAKE].width);
        fclose(f);
    }
    return 0;
}
