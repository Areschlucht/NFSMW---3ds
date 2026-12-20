#pragma once
#include <stdbool.h>
typedef unsigned char u8;
enum { GFX_BOTTOM = 1, GFX_LEFT = 0 };
u8 *gfxGetFramebuffer(int, int, void *, void *);
void GSPGPU_FlushDataCache(void *, unsigned);
void gfxScreenSwapBuffers(int, bool);
