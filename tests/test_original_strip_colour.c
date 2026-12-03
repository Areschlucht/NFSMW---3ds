#include "mw_original_strip_colour.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    /* Whole original rgbatoargb calls; psModulate scale2/clamp1 follows. */
    static const uint32_t cases[][3]={
        {0x18808080u,0x40404030u,0x80808060u},
        {0x19808080u,0x40404032u,0x80808064u},
        {0x6e808080u,0x404040dcu,0x808080ffu},
        {0xfe808080u,0x404040fcu,0x808080ffu},
        {0x00112233u,0x19110800u,0x32221000u},
        {0xffffffffu,0x7f7f7ffeu,0xfefefeffu},
        {0x80808080u,0x40404000u,0x80808000u}
    };
    for(unsigned i=0;i<sizeof(cases)/sizeof(cases[0]);i++){
        assert(mw_original_strip_fifo_rgba(cases[i][0])==cases[i][1]);
        assert(mw_original_strip_modulate_rgba(cases[i][0])==cases[i][2]);
    }
    puts("original strip colour: source FIFO and scale2 alpha regression PASS");
    return 0;
}
