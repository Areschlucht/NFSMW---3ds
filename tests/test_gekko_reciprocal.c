#include "mw_gekko_reciprocal.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static float value(uint32_t bits)
{float out;memcpy(&out,&bits,4);return out;}
static uint32_t bits(float v)
{uint32_t out;memcpy(&out,&v,4);return out;}
static void check(uint32_t input,uint32_t expected)
{assert(bits(mw_gekko_reciprocal_estimate(value(input)))==expected);}
int main(void)
{
    check(0,0x7f800000);check(0x80000000,0xff800000);
    check(0x7f800000,0);check(0xff800000,0x80000000);
    check(0x7f800001,0x7fc00001);check(0xff812345,0xffc12345);
    check(0x3f800000,0x3f7ff800);check(0xbf800000,0xbf7ff800);
    check(0x40000000,0x3efff800);check(0x3f000000,0x3ffff800);
    check(0x3f800100,0x3f7ff60f);check(0x3f800200,0x3f7ff41f);
    check(1,0x7f7fffff);check(0x80000001,0xff7fffff);
    check(0x00200000,0x7f7ff800);check(0x00400000,0x7efff800);
    check(0x7e000000,0x00fff800);check(0x7e800000,0);
    for(unsigned exponent=0;exponent<255;exponent++)for(unsigned low=0;low<256;low++){
        uint32_t input=(exponent<<23)|((low*32947u)&0x7fffff);
        uint32_t positive=bits(mw_gekko_reciprocal_estimate(value(input)));
        uint32_t negative=bits(mw_gekko_reciprocal_estimate(value(input|0x80000000)));
        assert(!(positive>>31)&&negative==(positive|0x80000000));
    }
    puts("Gekko reciprocal estimate edge cases PASS");return 0;
}
