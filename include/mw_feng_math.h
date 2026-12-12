#ifndef MW_FENG_MATH_H
#define MW_FENG_MATH_H
#include "mw_feng_key.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Converted original bASin lookup data. Caller owns immutable bytes and pack
 * for the full lifetime of bound callbacks. Open/bind are allocation-free,
 * bounded, and preserve output on rejection. No original table is in source. */
typedef struct { const unsigned char *data;size_t bytes; } MwFengMathPack;
bool mw_feng_math_open(MwFengMathPack *,const void *bytes,size_t size);
bool mw_feng_math_bind(const MwFengMathPack *,MwFengKeyMath *);
/* Original unsigned16 angle encoding, finite x in [-1,1]. */
bool mw_feng_math_asin(const MwFengMathPack *,float x,uint16_t *angle);
/* MwFengKeyMath-compatible providers. Arc-cosine requires bound pack context;
 * sine supports finite |x|<=400; square-root supports finite nonnegative x. */
bool mw_feng_math_arc_cosine(float x,float *out,void *context);
bool mw_feng_math_sine(float x,float *out,void *context);
bool mw_feng_math_square_root(float x,float *out,void *context);
#endif
