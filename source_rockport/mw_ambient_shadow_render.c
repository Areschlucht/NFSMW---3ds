#include "mw_ambient_shadow_render.h"
#include "mw_original_strip_colour.h"
#include "mw_original_shadow_view_bias.h"
#include <tex3ds.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifdef NFS_QA_SHADOW
/* Isolated pixel diagnosis only:1 skip in caller,2 hide player in caller,
   4 bypass depth,8 full source-texture alpha. Never enabled by default builds. */
extern unsigned mw_shadow_diagnostic_mode;
#endif
_Static_assert(sizeof(NfsVertex)==48,"Expected existing main vehicle vertex format");
static bool finite_array(const float *p,unsigned n)
{if(!p)return false;for(unsigned i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
void mw_ambient_shadow_render_close(MwAmbientShadowRender *r)
{
    if(!r)return;
    if(r->texture_ready)C3D_TexDelete(&r->texture);
    if(r->vertices)linearFree(r->vertices);
    memset(r,0,sizeof(*r));
}
bool mw_ambient_shadow_render_open(MwAmbientShadowRender *out,const char *path)
{
    if(!out||!path||out->ready||out->texture_ready||out->vertices)return false;
    MwAmbientShadowRender r={0};FILE *f=fopen(path,"rb");if(!f)return false;
    Tex3DS_Texture imported=Tex3DS_TextureImportStdio(f,&r.texture,NULL,false);fclose(f);
    if(!imported)return false;
    r.texture_ready=true;Tex3DS_TextureFree(imported);
    if(r.texture.width!=32||r.texture.height!=32){mw_ambient_shadow_render_close(&r);return false;}
    r.vertices=linearMemAlign(sizeof(NfsVertex)*MW_AMBIENT_SHADOW_RENDER_VERTICES,0x80);
    if(!r.vertices){mw_ambient_shadow_render_close(&r);return false;}
    BufInfo_Init(&r.buffer);
    if(BufInfo_Add(&r.buffer,r.vertices,sizeof(NfsVertex),4,0x3210)<0){mw_ambient_shadow_render_close(&r);return false;}
    C3D_TexSetFilter(&r.texture,GPU_LINEAR,GPU_NEAREST);
    C3D_TexSetWrap(&r.texture,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
    r.ready=true;*out=r;return true;
}
bool mw_ambient_shadow_render_pack(const MwOriginalAmbientShadowGeometry *g,const float origin[3],float scale,NfsVertex out[24])
{
    if(!g||!out||!finite_array(origin,3)||!isfinite(scale)||scale<=0||g->strip_mask&~7u)return false;
    NfsVertex packed[24];unsigned at=0;
    uint32_t primary=mw_original_strip_modulate_rgba(g->rgba);
    float color[4]={(float)(primary>>24)/255,(float)((primary>>16)&255)/255,(float)((primary>>8)&255)/255,(float)(primary&255)/255};
    for(unsigned row=0;row<3;row++)for(unsigned col=0;col<4;col++)for(unsigned next=0;next<2;next++){
        unsigned i=row*4+col+next*4;
        if(!finite_array(g->positions_source[i],3)||!finite_array(g->uv[i],2))return false;
        NfsVertex v={.normal={0,1,0}};
        v.position[0]=(g->positions_source[i][0]-origin[0])*scale;
        v.position[1]=(g->positions_source[i][2]-origin[1])*scale;
        v.position[2]=(-g->positions_source[i][1]-origin[2])*scale;
        v.uv[0]=g->uv[i][0];v.uv[1]=1-g->uv[i][1];memcpy(v.color,color,sizeof(color));
        if(!finite_array(v.position,3)||!finite_array(v.uv,2))return false;
        packed[at++]=v;
    }
    memcpy(out,packed,sizeof(packed));return true;
}
bool mw_ambient_shadow_render_draw(MwAmbientShadowRender *r,const MwOriginalAmbientShadowGeometry *g,const MwAmbientShadowRenderConfig *c)
{
    if(!r||!r->ready||!r->vertices||!g||!c||!c->program||!c->attributes||!c->projection||!c->view||
       c->projection_location<0||c->model_location<0||c->lighting_location<0||g->strip_mask&~7u)return false;
    if(!g->strip_mask)return true;
    float bias;
    if(!mw_original_shadow_view_bias(c->eye_source,c->car_position_source,&bias))return false;
    C3D_Mtx shadow_view=*c->view;
    for(unsigned row=0;row<3;row++)for(unsigned col=0;col<4;col++)shadow_view.r[row].c[col]*=bias;
    if(!mw_ambient_shadow_render_pack(g,c->viewer_origin,c->world_scale,r->vertices))return false;
    GSPGPU_FlushDataCache(r->vertices,sizeof(NfsVertex)*24);
    C3D_BindProgram(c->program);C3D_SetAttrInfo(c->attributes);C3D_SetBufInfo(&r->buffer);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,c->projection_location,c->projection);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,c->model_location,&shadow_view);
    C3D_FVUnifSet(GPU_VERTEX_SHADER,c->lighting_location,1,0,0,0);
    C3D_CullFace(GPU_CULL_NONE);C3D_AlphaTest(false,GPU_ALWAYS,0);
    C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_COLOR);
#ifdef NFS_QA_SHADOW
    if(mw_shadow_diagnostic_mode&4u)C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
#endif
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ZERO);
    C3D_TexBind(0,&r->texture);
    C3D_TexEnv *env=C3D_GetTexEnv(0);
    C3D_TexEnvSrc(env,C3D_Alpha,GPU_TEXTURE0,GPU_CONSTANT,0);C3D_TexEnvFunc(env,C3D_Alpha,GPU_MODULATE);
    C3D_TexEnvColor(env,((mw_original_strip_modulate_rgba(g->rgba)&255u)<<24)|0x00808080u);
#ifdef NFS_QA_SHADOW
    if(mw_shadow_diagnostic_mode&8u)C3D_TexEnvColor(env,0xff808080u);
#endif
    for(unsigned strip=0;strip<3;strip++)if(g->strip_mask&(1u<<strip))C3D_DrawArrays(GPU_TRIANGLE_STRIP,strip*8,8);
    /* DrawArrays flushes the stage's dirty bit. Reacquire it so this restore
       reaches the GPU before the next vehicle draw, rather than only changing
       the CPU copy and leaving the shadow's low constant alpha active. */
    env=C3D_GetTexEnv(0);
    C3D_TexEnvSrc(env,C3D_Alpha,GPU_TEXTURE0,GPU_PRIMARY_COLOR,0);
    return true;
}
