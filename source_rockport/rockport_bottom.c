#include <3ds.h>
#include <stdio.h>
#include <string.h>
#include "rockport_bottom.h"

static unsigned char ui_pixels[MW_UI_BYTES];
static bool ui_pending;

unsigned char *rockport_bottom_scratch(void)
{
    return ui_pixels;
}

void rockport_bottom_render(const MwUiModel *ui, const unsigned char *map)
{
    if (!mw_ui_render(ui_pixels, sizeof(ui_pixels), ui, map)) return;
    ui_pending = true;
#ifdef NFS_CAPTURE_UI
    static bool captured;
    if(!captured&&ui->mode==MW_UI_DRIVE&&ui->road_status==MW_UI_ROAD_LOADED){
        FILE *capture=fopen("sdmc:/3ds/nfsmw-rockport/ui-diagnostic.rgb565","wb");
        if(capture){(void)fwrite(ui_pixels,1,sizeof(ui_pixels),capture);fclose(capture);captured=true;}
    }
#endif
}

void rockport_bottom_present(bool hide)
{
    /* mw_ui_render already produces column-major RGB565. Only swap the
       lower LCD after writing a complete frame. Citro3D owns only the top. */
    static bool blank;
    /* Startup scratch and the last pre-movie HUD are never valid frames.
       A failed framebuffer acquisition leaves the complete frame pending. */
    if (hide ? blank : !ui_pending) return;
    u8 *back = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
    if (!back) return;
    if (hide) memset(back, 0, MW_UI_BYTES);
    else memcpy(back, ui_pixels, MW_UI_BYTES);
    GSPGPU_FlushDataCache(back, MW_UI_BYTES);
    gfxScreenSwapBuffers(GFX_BOTTOM, false);
    blank = hide;
    ui_pending = false;
}
