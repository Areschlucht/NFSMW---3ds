#include "mw_gekko_reciprocal.h"
#include <stdint.h>
#include <string.h>

/* Functional coefficients identified by querying segment starts and the
 * second interpolation tick of the checksum-pinned host reference. Native
 * arithmetic and IEEE reconstruction are independent. See derive tool for
 * query provenance and exhaustive normalized-mantissa comparisons. */
typedef struct {uint32_t intercept;uint16_t decrement;} ReciprocalSegment;
static const ReciprocalSegment segments[32]={
    {8386560,993},{7878656,935},{7399936,881},{6948864,832},
    {6522880,787},{6119936,746},{5738496,708},{5376000,672},
    {5031936,639},{4704768,609},{4392960,581},{4096000,554},
    {3812352,530},{3540992,507},{3281920,485},{3033600,465},
    {2795520,446},{2567168,428},{2348544,411},{2137600,395},
    {1935360,380},{1740800,366},{1551872,347},{1374208,347},
    {1197056,323},{1031680,323},{866304,301},{712192,301},
    {558080,282},{413696,282},{269312,264},{134144,262}
};
static float number(uint32_t bits)
{float value;memcpy(&value,&bits,4);return value;}
float mw_gekko_reciprocal_estimate(float value)
{
    uint32_t bits;memcpy(&bits,&value,4);
    uint32_t sign=bits&UINT32_C(0x80000000),fraction=bits&UINT32_C(0x007fffff);
    unsigned encoded=(bits>>23)&255;
    if(encoded==255){
        if(fraction)return number(bits|UINT32_C(0x00400000));
        return number(sign);
    }
    if(!encoded&&!fraction)return number(sign|UINT32_C(0x7f800000));
    int exponent=(int)encoded;
    if(!encoded){
        exponent=1;
        while(!(fraction&UINT32_C(0x00800000))){fraction<<=1;--exponent;}
        fraction&=UINT32_C(0x007fffff);
    }
    if(exponent < -1)return number(sign|UINT32_C(0x7f7fffff));
    if(exponent >= 253)return number(sign);
    unsigned tick=fraction>>8;
    const ReciprocalSegment *s=segments+(tick>>10);
    uint32_t mantissa=s->intercept-((s->decrement*(tick&1023u)+1u)>>1);
    return number(sign|((uint32_t)(253-exponent)<<23)|mantissa);
}
