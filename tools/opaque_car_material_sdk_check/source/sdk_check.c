#include "mw_opaque_car_material_render.h"
#include <string.h>
int main(void)
{
    gfxInitDefault();
    if(!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)){gfxExit();return 1;}
    MwOpaqueCarMaterialRender renderer={0};
    C3D_Tex neutral;bool texture_ready=C3D_TexInit(&neutral,8,8,GPU_RGBA8);
    if(texture_ready){memset(neutral.data,0,8*8*4);C3D_TexFlush(&neutral);}
    bool ok=texture_ready&&mw_opaque_car_material_render_open(&renderer,&neutral);
    C3D_FrameSync();mw_opaque_car_material_render_close(&renderer);C3D_Fini();
    if(texture_ready)C3D_TexDelete(&neutral);
    gfxExit();return ok?0:2;
}
