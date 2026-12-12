/* Exponential reduction/polynomial follows the fdlibm family.
 * Original USA GC expf8031C740 constants and fused/separate rounding order
 * are recovered here. No executable bytes or authored asset data are used.
 *
 * Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
 * Developed at SunPro, a Sun Microsystems, Inc. business.
 * Permission to use, copy, modify, and distribute this software is freely
 * granted, provided that this notice is preserved.
 */
#include "mw_original_exp.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

static float f32(float value){volatile float rounded=value;return rounded;}
static uint32_t bits(float value){uint32_t word;memcpy(&word,&value,4);return word;}
static float number(uint32_t word){float value;memcpy(&value,&word,4);return value;}

bool mw_original_exp(float x,float *out)
{
    if(!out||!isfinite(x)||x< -100||x>0)return false;
    uint32_t magnitude=bits(x)&0x7fffffffu;
    float hi=0,lo=0;int k=0;
    if(magnitude>0x3eb17218u){
        /* Signed ln(2) split is 0x3f317180/0x3717f7d1, rather than a
           later fdlibm split. The caller contract is nonpositive input. */
        if(magnitude<=0x3f851591u){
            hi=f32(x+0x1.62e3p-1f);lo=-0x1.2fefa2p-17f;k=-1;
        }else{
            k=(int)fmaf(x,0x1.715476p+0f,-.5f);
            float multiple=(float)k;
            hi=f32(x-f32(multiple*0x1.62e3p-1f));
            lo=f32(multiple*0x1.2fefa2p-17f);
        }
        x=f32(hi-lo);
    }else if(magnitude<=0x317fffffu){
        *out=f32(1+x);return true;
    }
    float square=f32(x*x);
    float polynomial=fmaf(square,0x1.637698p-25f,-0x1.bbd41cp-20f);
    polynomial=fmaf(square,polynomial,0x1.1566aap-14f);
    polynomial=fmaf(square,polynomial,-0x1.6c16c2p-9f);
    polynomial=fmaf(square,polynomial,0x1.555556p-3f);
    float correction=f32(x-f32(square*polynomial));
    float product=f32(x*correction),result;
    if(k==0){
        float fraction=f32(product/f32(correction-2));
        result=f32(1-f32(fraction-x));
    }else{
        float fraction=f32(product/f32(2-correction));
        result=f32(1-f32(f32(lo-fraction)-hi));
        if(k< -125){
            uint32_t word=bits(result)+(uint32_t)(k+100)*0x00800000u;
            result=f32(number(word)*0x1p-100f);
        }else{
            result=number(bits(result)+(uint32_t)k*0x00800000u);
        }
    }
    if(!isfinite(result)||result<0)return false;
    *out=result;return true;
}
