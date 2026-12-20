#include <3ds.h>
#include "rockport_bottom.h"
#include <assert.h>
#include <string.h>

static u8 back[MW_UI_BYTES];
static unsigned swaps, flushes;
static bool available;
u8 *gfxGetFramebuffer(int screen, int eye, void *w, void *h)
{
    assert(screen == GFX_BOTTOM && eye == GFX_LEFT);
    return available ? back : NULL;
}
void GSPGPU_FlushDataCache(void *buffer, unsigned size)
{
    assert(buffer == back && size == sizeof back);
    ++flushes;
}
void gfxScreenSwapBuffers(int screen, bool stereo)
{
    assert(screen == GFX_BOTTOM && !stereo);
    ++swaps;
    assert(swaps == flushes);
}
bool mw_ui_render(u8 *out, size_t bytes, const MwUiModel *ui, const u8 *map)
{
    if (!ui) return false;
    memset(out, 42, bytes);
    return true;
}
int main(void)
{
    MwUiModel ui = {0};
    available = true;
    memset(rockport_bottom_scratch(), 17, MW_UI_BYTES);
    rockport_bottom_present(false);
    assert(!swaps);
    available = false;
    rockport_bottom_render(&ui, NULL);
    rockport_bottom_present(false);
    assert(!swaps);
    available = true;
    rockport_bottom_present(false);
    rockport_bottom_present(false);
    assert(swaps == 1 && back[0] == 42 && back[MW_UI_BYTES-1] == 42);
    rockport_bottom_present(true);
    rockport_bottom_present(true);
    rockport_bottom_render(NULL, NULL);
    rockport_bottom_present(false);
    assert(swaps == 2 && !back[0] && !back[MW_UI_BYTES-1]);
    rockport_bottom_render(&ui, NULL);
    rockport_bottom_present(false);
    assert(swaps == 3 && back[0] == 42);
}
