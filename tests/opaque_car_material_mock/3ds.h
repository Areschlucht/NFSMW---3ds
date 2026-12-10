#ifndef MW_OPAQUE_MOCK_3DS_H
#define MW_OPAQUE_MOCK_3DS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef uint32_t u32;
#define R_FAILED(v) ((v)<0)
void GSPGPU_FlushDataCache(void *,uint32_t);
#endif
