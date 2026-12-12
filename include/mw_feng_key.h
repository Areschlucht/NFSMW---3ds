#ifndef MW_FENG_KEY_H
#define MW_FENG_KEY_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* Original FEGenericVal words in native endianness. Types: 1 signed integer,
 * 2 float, 3 float2, 4 float3, 5 quaternion XYZW, 6 signed BGRA color.
 * A track stores its base key first, followed by ordered delta keys.
 * Original FEng time units are 1200/second, not milliseconds. */
typedef struct { int32_t time_units; uint32_t words[4]; } MwFengKey;
typedef struct {
    uint8_t parameter_type,parameter_size,interpolation,action;
    int32_t length_time_units;
    const MwFengKey *keys;
    size_t key_count;
} MwFengKeyTrack;
/* Quaternion interior interpolation depends on original quantized FEngACos,
 * FEngSin and FEngSqrt providers. No host-math replacement is guessed here.
 * Providers return false when their input/source data is unsupported. */
typedef bool (*MwFengKeyScalar)(float input,float *output,void *context);
typedef struct {
    MwFengKeyScalar arc_cosine,sine,square_root;
    void *context;
} MwFengKeyMath;
enum { MW_FENG_KEY_INVALID=0, MW_FENG_KEY_OK=1, MW_FENG_KEY_UNSUPPORTED=-1 };
/* Standard FEKeyInterp semantics: action bit0x80 does not suppress evaluation.
 * Caller implements FEKeyInterpFast cache policy separately. Interpolation0
 * copies a selected key; 1/3 evaluate base+delta. Actions0/1 supported for
 * linear tracks. Unsupported/invalid input preserves all output words.
 * No allocation, I/O, borrowed-pointer retention, or object-field writes. */
int mw_feng_key_evaluate(const MwFengKeyTrack *,int32_t time_units,
                         const MwFengKeyMath *,uint32_t output[4]);
#endif
