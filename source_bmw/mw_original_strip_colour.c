#include "mw_original_strip_colour.h"
uint32_t mw_original_strip_fifo_rgba(uint32_t word)
{
    return ((word&255u)>>1)<<24|(((word>>8)&255u)>>1)<<16|
        (((word>>16)&255u)>>1)<<8|((word>>23)&254u);
}
uint32_t mw_original_strip_modulate_rgba(uint32_t word)
{
    uint32_t fifo=mw_original_strip_fifo_rgba(word),out=0;
    for(unsigned shift=0;shift<32;shift+=8){
        uint32_t value=((fifo>>shift)&255u)*2u;
        out|=(value>255u?255u:value)<<shift;
    }
    return out;
}
