#include "mw_projected_shadow_render.h"
#include "mw_original_strip_colour.h"
#include "mw_original_shadow_view_bias.h"
#include <tex3ds.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifdef NFS_QA_SHADOW
extern unsigned mw_shadow_diagnostic_mode;
#endif
static bool finite_array(const float *p,unsigned n)
{if(!p)return false;for(unsigned i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
void mw_projected_shadow_render_close(MwProjectedShadowRender *r)
{
    if(!r)return;
    if(r->texture_ready)C3D_TexDelete(&r->texture);
    if(r->vertices)linearFree(r->vertices);
    if(r->indices)linearFree(r->indices);
    memset(r,0,sizeof(*r));
}
bool mw_projected_shadow_render_open(MwProjectedShadowRender *out,const char *path)
{
    if(!out||!path||out->ready||out->texture_ready||out->vertices||out->indices)return false;
    MwProjectedShadowRender r={0};FILE *f=fopen(path,"rb");if(!f)return false;
    Tex3DS_Texture imported=Tex3DS_TextureImportStdio(f,&r.texture,NULL,false);fclose(f);
    if(!imported)return false;
    r.texture_ready=true;Tex3DS_TextureFree(imported);
    if(r.texture.width!=8||r.texture.height!=8)goto failure;
    r.vertices=linearMemAlign(sizeof(NfsVertex)*MW_PROJECTED_SHADOW_MAX_VERTICES,0x80);
    r.indices=linearMemAlign(sizeof(uint16_t)*MW_PROJECTED_SHADOW_MAX_INDICES,0x80);
    if(!r.vertices||!r.indices)goto failure;
    BufInfo_Init(&r.buffer);
    if(BufInfo_Add(&r.buffer,r.vertices,sizeof(NfsVertex),4,0x3210)<0)goto failure;
    C3D_TexSetFilter(&r.texture,GPU_LINEAR,GPU_NEAREST);
    C3D_TexSetWrap(&r.texture,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
    r.ready=true;*out=r;return true;
failure:mw_projected_shadow_render_close(&r);return false;
}
static void position(const float source[3],const float origin[3],float scale,float out[3])
{out[0]=(source[0]-origin[0])*scale;out[1]=(source[2]-origin[1])*scale;out[2]=(-source[1]-origin[2])*scale;}
bool mw_projected_shadow_render_pack(const MwOriginalProjectedShadowGeometry *g,const float origin[3],float scale,
    NfsVertex out[MW_PROJECTED_SHADOW_MAX_VERTICES],uint16_t indices[MW_PROJECTED_SHADOW_MAX_INDICES],unsigned *index_count)
{
    if(!g||!out||!indices||!index_count||!finite_array(origin,3)||!isfinite(scale)||scale<=0||
       g->vertex_count>MW_PROJECTED_SHADOW_MAX_VERTICES||g->strip_count>MW_PROJECTED_SHADOW_MAX_STRIPS)return false;
    unsigned count=0;
    for(unsigned s=0;s<g->strip_count;s++){
        unsigned first=g->strips[s].first,n=g->strips[s].count;
        if(n<3||first+n>g->vertex_count||count+(n-2)*3>MW_PROJECTED_SHADOW_MAX_INDICES)return false;
        count+=(n-2)*3;
    }
    for(unsigned i=0;i<g->vertex_count;i++){
        const MwOriginalProjectedShadowVertex *v=g->vertices+i;float p[3];
        if(!finite_array(v->position_source,3)||!finite_array(v->uv,2))return false;
        position(v->position_source,origin,scale,p);if(!finite_array(p,3))return false;
    }
    uint32_t primary=mw_original_strip_modulate_rgba(g->rgba);
    float color[4]={(float)(primary>>24)/255,(float)((primary>>16)&255)/255,(float)((primary>>8)&255)/255,(float)(primary&255)/255};
    for(unsigned i=0;i<g->vertex_count;i++){
        NfsVertex v={.normal={0,1,0}};position(g->vertices[i].position_source,origin,scale,v.position);
        v.uv[0]=g->vertices[i].uv[0];v.uv[1]=1-g->vertices[i].uv[1];memcpy(v.color,color,sizeof(color));out[i]=v;
    }
    unsigned at=0;
    for(unsigned s=0;s<g->strip_count;s++)for(unsigned i=0;i+2<g->strips[s].count;i++){
        unsigned first=g->strips[s].first+i;
        indices[at++]=(uint16_t)(first+(i&1));indices[at++]=(uint16_t)(first+!(i&1));indices[at++]=(uint16_t)(first+2);
    }
    *index_count=count;return true;
}
bool mw_projected_shadow_render_draw(MwProjectedShadowRender *r,const MwOriginalProjectedShadowGeometry *g,const MwAmbientShadowRenderConfig *c)
{
    if(!r||!r->ready||!r->vertices||!r->indices||!g||!c||!c->program||!c->attributes||!c->projection||!c->view||
       c->projection_location<0||c->model_location<0||c->lighting_location<0)return false;
    float bias;if(!mw_original_shadow_view_bias(c->eye_source,c->car_position_source,&bias))return false;
    unsigned count;
    if(!mw_projected_shadow_render_pack(g,c->viewer_origin,c->world_scale,r->vertices,r->indices,&count))return false;
    if(!count)return true;
    C3D_Mtx shadow_view=*c->view;
    for(unsigned row=0;row<3;row++)for(unsigned col=0;col<4;col++)shadow_view.r[row].c[col]*=bias;
    GSPGPU_FlushDataCache(r->vertices,sizeof(NfsVertex)*g->vertex_count);GSPGPU_FlushDataCache(r->indices,sizeof(uint16_t)*count);
    C3D_BindProgram(c->program);C3D_SetAttrInfo(c->attributes);C3D_SetBufInfo(&r->buffer);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,c->projection_location,c->projection);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,c->model_location,&shadow_view);
    C3D_FVUnifSet(GPU_VERTEX_SHADER,c->lighting_location,1,0,0,0);
    C3D_CullFace(GPU_CULL_NONE);C3D_AlphaTest(false,GPU_ALWAYS,0);C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_COLOR);
#ifdef NFS_QA_SHADOW
    if(mw_shadow_diagnostic_mode&4u)C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
#endif
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ZERO);C3D_TexBind(0,&r->texture);
    C3D_TexEnv *env=C3D_GetTexEnv(0);C3D_TexEnvSrc(env,C3D_Alpha,GPU_TEXTURE0,GPU_CONSTANT,0);C3D_TexEnvFunc(env,C3D_Alpha,GPU_MODULATE);
    C3D_TexEnvColor(env,((mw_original_strip_modulate_rgba(g->rgba)&255u)<<24)|0x00808080u);
#ifdef NFS_QA_SHADOW
    if(mw_shadow_diagnostic_mode&8u)C3D_TexEnvColor(env,0xff808080u);
#endif
    C3D_DrawElements(GPU_TRIANGLES,(int)count,C3D_UNSIGNED_SHORT,r->indices);
    env=C3D_GetTexEnv(0);C3D_TexEnvSrc(env,C3D_Alpha,GPU_TEXTURE0,GPU_PRIMARY_COLOR,0);return true;
}
