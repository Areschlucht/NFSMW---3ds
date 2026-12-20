#include "mw_feng_image.h"
#include <math.h>

static float f32(float value){volatile float rounded=value;return rounded;}
static bool dimensions(uint32_t width,uint32_t height)
{return width>0&&height>0&&width<=32767&&height<=32767;}
uint32_t mw_feng_image_texture_flags(uint32_t flags,uint32_t old_handle,uint32_t new_handle)
{return old_handle==new_handle?flags:flags|UINT32_C(0x02400000);}
bool mw_feng_image_get_bottom_right(const float normalized[2],uint32_t width,uint32_t height,float pixels[2])
{
    if(!normalized||!pixels||!dimensions(width,height)||!isfinite(normalized[0])||!isfinite(normalized[1]))return false;
    float u=f32(normalized[0]*(float)width),v=f32(normalized[1]*(float)height);
    if(!isfinite(u)||!isfinite(v))return false;
    pixels[0]=u;pixels[1]=v;return true;
}
bool mw_feng_image_set_bottom_right(float u,float v,uint32_t width,uint32_t height,
    uint32_t flags,float normalized[2],uint32_t *new_flags)
{
    if(!normalized||!new_flags||!dimensions(width,height)||!isfinite(u)||!isfinite(v))return false;
    float right=f32(u/(float)width),bottom=f32(v/(float)height);
    if(!isfinite(right)||!isfinite(bottom))return false;
    normalized[0]=right;normalized[1]=bottom;*new_flags=flags|UINT32_C(0x00400000);return true;
}
bool mw_feng_image_get_center(const MwFengObjectData *data,float center[2])
{
    if(!data||!center||!isfinite(data->position[0])||!isfinite(data->position[1]))return false;
    center[0]=data->position[0];center[1]=data->position[1];return true;
}
bool mw_feng_image_set_center(MwFengObjectData *data,float x,float y)
{
    if(!data||!isfinite(x)||!isfinite(y))return false;
    data->position[0]=x;data->position[1]=y;return true;
}
bool mw_feng_image_set_top_left_y(MwFengObjectData *data,float y)
{
    if(!data||!isfinite(y)||!isfinite(data->position[0])||
       !isfinite(data->size[0])||!isfinite(data->size[1]))return false;
    float left=f32(data->position[0]-f32(data->size[0]*.5f));
    float x=fmaf(data->size[0],.5f,left),center_y=fmaf(data->size[1],.5f,y);
    if(!isfinite(x)||!isfinite(center_y))return false;
    data->position[0]=x;data->position[1]=center_y;return true;
}
