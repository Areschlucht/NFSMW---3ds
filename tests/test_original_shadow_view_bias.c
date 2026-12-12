#include "mw_original_shadow_view_bias.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(void)
{
    float eye[3]={0,0,1},car[3]={0,0,0},scale=-99;
    assert(mw_original_shadow_view_bias(eye,car,&scale)&&scale==.75f);
    eye[2]=4;assert(mw_original_shadow_view_bias(eye,car,&scale)&&scale==.9375f);
    eye[2]=.125f;assert(mw_original_shadow_view_bias(eye,car,&scale)&&scale==-1);
    eye[2]=0;scale=17;assert(!mw_original_shadow_view_bias(eye,car,&scale)&&scale==17);
    eye[0]=NAN;assert(!mw_original_shadow_view_bias(eye,car,&scale)&&scale==17);
    assert(!mw_original_shadow_view_bias(NULL,car,&scale)&&scale==17);
    puts("original shadow sort bias: source units, scale and invalid input PASS");return 0;
}
