#include "mw_opaque_car_material_render.h"
#include "opaque_car_material_shbin.h"
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <string.h>
_Static_assert(sizeof(MwOpaqueCarMaterialVertex)==64,"Expected flat five-attribute layout");
static bool finite_array(const float *p,unsigned n)
{if(!p)return false;for(unsigned i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
static bool matrix(const C3D_Mtx *m)
{if(!m)return false;for(unsigned r=0;r<4;r++)if(!finite_array(m->r[r].c,4))return false;return true;}
static bool normal_matrix(const C3D_Mtx *m)
{
    if(!matrix(m))return false;
    double a=m->r[0].c[3],b=m->r[0].c[2],c=m->r[0].c[1];
    double d=m->r[1].c[3],e=m->r[1].c[2],f=m->r[1].c[1];
    double g=m->r[2].c[3],h=m->r[2].c[2],i=m->r[2].c[1];
    double determinant=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);
    return isfinite(determinant)&&determinant!=0;
}
static bool texture(const C3D_Tex *t)
{return t&&t->data&&t->width>=8&&t->height>=8&&t->width<=1024&&t->height<=1024&&!(t->width&(t->width-1))&&!(t->height&(t->height-1));}
bool mw_opaque_car_material_render_validate(const MwOpaqueCarMaterialDraw *d)
{
    if(!d||!d->vertices||!d->batches||!d->vertex_count||d->vertex_count>MW_OPAQUE_CAR_MAX_VERTICES||
       !d->batch_count||d->batch_count>MW_OPAQUE_CAR_MAX_BATCHES||!matrix(d->projection)||!d->output||
       !d->output->frameBuf.colorBuf||!d->output->frameBuf.depthBuf||d->output->frameBuf.colorFmt!=GPU_RB_RGBA8||
       !((d->output->frameBuf.width==240&&d->output->frameBuf.height==400)||
         (d->output->frameBuf.width==256&&d->output->frameBuf.height==512)))return false;
    for(unsigned b=0;b<d->batch_count;b++){
        const MwOpaqueCarMaterialBatch *p=d->batches+b;
        if(!p->count||p->first%3||p->count%3||(uint64_t)p->first+p->count>d->vertex_count||
           p->source_blend_mode||(p->source_alpha_test_mode!=0&&p->source_alpha_test_mode!=2)||
           !texture(p->base)||!texture(p->environment)||!matrix(&p->model_view)||!normal_matrix(&p->normal_view))return false;
    }
    for(unsigned i=0;i<d->vertex_count;i++){
        const MwOpaqueCarMaterialVertex *v=d->vertices+i;
        if(!finite_array(v->position,3)||!finite_array(v->source_normal,3)||!finite_array(v->base_uv,2)||
           !finite_array(v->colour0,4)||!finite_array(v->colour1,4)||
           !(v->source_normal[0]||v->source_normal[1]||v->source_normal[2]))return false;
        for(unsigned c=0;c<4;c++)if(v->colour0[c]<0||v->colour0[c]>1||v->colour1[c]<0||v->colour1[c]>1)return false;
    }
    return true;
}
void mw_opaque_car_material_render_close(MwOpaqueCarMaterialRender *r)
{
    if(!r)return;
    if(r->ready){C3D_TexBind(0,NULL);C3D_TexBind(1,r->neutral_2d);C3D_TexBind(2,r->neutral_2d);}
    if(r->transport)C3D_RenderTargetDelete(r->transport);
    if(r->texture_ready)C3D_TexDelete(&r->colour1);
    if(r->program_ready)shaderProgramFree(&r->program);
    if(r->shader)DVLB_Free(r->shader);
    memset(r,0,sizeof(*r));
}
bool mw_opaque_car_material_render_open(MwOpaqueCarMaterialRender *out,C3D_Tex *neutral_2d)
{
    if(!out||out->ready||out->texture_ready||out->program_ready||out->shader||out->transport||
       !texture(neutral_2d)||C3D_TexGetType(neutral_2d)!=GPU_TEX_2D)return false;
    MwOpaqueCarMaterialRender r={.neutral_2d=neutral_2d};
    r.shader=DVLB_ParseFile((u32 *)opaque_car_material_shbin,opaque_car_material_shbin_size);
    if(!r.shader||!r.shader->numDVLE||R_FAILED(shaderProgramInit(&r.program)))goto failure;
    r.program_ready=true;
    if(R_FAILED(shaderProgramSetVsh(&r.program,&r.shader->DVLE[0])))goto failure;
    r.projection_location=shaderInstanceGetUniformLocation(r.program.vertexShader,"projection");
    r.model_location=shaderInstanceGetUniformLocation(r.program.vertexShader,"modelView");
    r.normal_location=shaderInstanceGetUniformLocation(r.program.vertexShader,"normalView");
    r.selector_location=shaderInstanceGetUniformLocation(r.program.vertexShader,"selector");
    r.environment_uv_location=shaderInstanceGetUniformLocation(r.program.vertexShader,"environmentUv");
    if(r.projection_location<0||r.model_location<0||r.normal_location<0||r.selector_location<0||r.environment_uv_location<0)goto failure;
    if(!C3D_TexInitWithParams(&r.colour1,NULL,(C3D_TexInitParams){.width=256,.height=512,.format=GPU_RGBA8,.type=GPU_TEX_PROJECTION,.onVram=true}))goto failure;
    r.texture_ready=true;C3D_TexSetFilter(&r.colour1,GPU_NEAREST,GPU_NEAREST);C3D_TexSetWrap(&r.colour1,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
    r.transport=C3D_RenderTargetCreateFromTex(&r.colour1,GPU_TEXFACE_2D,0,GPU_RB_DEPTH24_STENCIL8);
    if(!r.transport)goto failure;
    AttrInfo_Init(&r.attributes);
    if(AttrInfo_AddLoader(&r.attributes,0,GPU_FLOAT,3)<0||AttrInfo_AddLoader(&r.attributes,1,GPU_FLOAT,3)<0||
       AttrInfo_AddLoader(&r.attributes,2,GPU_FLOAT,2)<0||AttrInfo_AddLoader(&r.attributes,3,GPU_FLOAT,4)<0||
       AttrInfo_AddLoader(&r.attributes,4,GPU_FLOAT,4)<0)goto failure;
    r.ready=true;*out=r;return true;
failure:mw_opaque_car_material_render_close(&r);return false;
}
static void reset(void)
{
    C3D_LightEnvBind(NULL);C3D_TexEnvBufUpdate(C3D_Both,0);
    for(unsigned i=0;i<6;i++)C3D_TexEnvInit(C3D_GetTexEnv(i));
    C3D_AlphaTest(false,GPU_ALWAYS,0);C3D_CullFace(GPU_CULL_NONE);
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
}
static void neutral(MwOpaqueCarMaterialRender *r)
{
    reset();C3D_TexEnv *e=C3D_GetTexEnv(0);
    C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE0,GPU_PRIMARY_COLOR,0);C3D_TexEnvFunc(e,C3D_Both,GPU_MODULATE);
    C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_ALL);C3D_TexBind(0,NULL);C3D_TexBind(1,r->neutral_2d);C3D_TexBind(2,r->neutral_2d);
}
static uint32_t constant(uint32_t source,bool enabled)
{return enabled?source>>24|((source>>8)&0xff00u)|((source<<8)&0xff0000u)|source<<24:0;}
static void diffuse(void)
{
    reset();C3D_TexEnv *e=C3D_GetTexEnv(0);
    C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE1,GPU_PRIMARY_COLOR,0);C3D_TexEnvFunc(e,C3D_Both,GPU_MODULATE);
    C3D_TexEnvScale(e,C3D_Both,GPU_TEVSCALE_2);C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_ALL);
}
static void highlights(const MwOpaqueCarMaterialBatch *b)
{
    reset();C3D_TexEnvBufUpdate(C3D_Alpha,1);
    C3D_TexEnv *e=C3D_GetTexEnv(0);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0,GPU_CONSTANT,0);C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_SRC_ALPHA,GPU_TEVOP_RGB_SRC_COLOR,0);
    C3D_TexEnvFunc(e,C3D_RGB,GPU_MODULATE);C3D_TexEnvColor(e,constant(b->k0_rgba,b->material_enabled));
    C3D_TexEnvSrc(e,C3D_Alpha,GPU_TEXTURE1,GPU_PRIMARY_COLOR,0);C3D_TexEnvFunc(e,C3D_Alpha,GPU_MODULATE);
    e=C3D_GetTexEnv(1);C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0,GPU_CONSTANT,GPU_PREVIOUS);
    C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_ONE_MINUS_SRC_ALPHA,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_COLOR);
    C3D_TexEnvFunc(e,C3D_RGB,GPU_MULTIPLY_ADD);C3D_TexEnvColor(e,constant(b->k1_rgba,b->material_enabled));
    e=C3D_GetTexEnv(2);C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_TEXTURE2,0);C3D_TexEnvFunc(e,C3D_RGB,GPU_MODULATE);
    e=C3D_GetTexEnv(3);C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_PREVIOUS_BUFFER,0);
    C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_ALPHA,0);C3D_TexEnvFunc(e,C3D_RGB,GPU_MODULATE);
    e=C3D_GetTexEnv(4);C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0,GPU_PREVIOUS_BUFFER,GPU_PREVIOUS);
    C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_ALPHA,GPU_TEVOP_RGB_SRC_COLOR);
    C3D_TexEnvFunc(e,C3D_RGB,GPU_MULTIPLY_ADD);C3D_TexEnvScale(e,C3D_RGB,GPU_TEVSCALE_4);
    C3D_DepthTest(true,GPU_EQUAL,GPU_WRITE_COLOR);
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ONE,GPU_ZERO,GPU_ONE);
}
static void uniforms(MwOpaqueCarMaterialRender *r,const MwOpaqueCarMaterialBatch *b)
{
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,r->model_location,&b->model_view);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,r->normal_location,&b->normal_view);
    C3D_FVUnifSet(GPU_VERTEX_SHADER,r->environment_uv_location,.5f,b->environment_v_flip?.5f:-.5f,.5f,0);
}
bool mw_opaque_car_material_render_draw(MwOpaqueCarMaterialRender *r,const MwOpaqueCarMaterialDraw *d)
{
    if(!r||!r->ready||!r->transport||!r->texture_ready||!texture(r->neutral_2d)||C3D_TexGetType(r->neutral_2d)!=GPU_TEX_2D||
       r->neutral_2d->data==r->colour1.data||!mw_opaque_car_material_render_validate(d)||
       d->output==r->transport||d->output->frameBuf.colorBuf==r->colour1.data)return false;
    for(unsigned i=0;i<d->batch_count;i++)if(d->batches[i].base->data==r->colour1.data||d->batches[i].environment->data==r->colour1.data)return false;
    BufInfo_Init(&r->buffers);
    if(BufInfo_Add(&r->buffers,d->vertices,sizeof(*d->vertices),5,0x43210)<0)return false;
    if(!C3D_FrameDrawOn(d->output))return false;
    C3D_SetViewport(0,0,240,400);
    if(!C3D_FrameDrawOn(r->transport))return false;
    C3D_SetViewport(0,0,240,400);C3D_RenderTargetClear(r->transport,C3D_CLEAR_ALL,0,0);
    C3D_BindProgram(&r->program);C3D_SetAttrInfo(&r->attributes);C3D_SetBufInfo(&r->buffers);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,r->projection_location,d->projection);
    GSPGPU_FlushDataCache((void *)d->vertices,sizeof(*d->vertices)*d->vertex_count);
    reset();C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_ALL);C3D_TexBind(0,NULL);C3D_TexBind(1,r->neutral_2d);C3D_TexBind(2,r->neutral_2d);
    C3D_TexEnv *e=C3D_GetTexEnv(0);C3D_TexEnvSrc(e,C3D_Both,GPU_PRIMARY_COLOR,0,0);C3D_TexEnvFunc(e,C3D_Both,GPU_REPLACE);
    C3D_FVUnifSet(GPU_VERTEX_SHADER,r->selector_location,1,0,0,0);
    for(unsigned i=0;i<d->batch_count;i++){uniforms(r,d->batches+i);C3D_DrawArrays(GPU_TRIANGLES,(int)d->batches[i].first,(int)d->batches[i].count);}
    if(!C3D_FrameDrawOn(d->output)){neutral(r);return false;}
    C3D_SetViewport(0,0,240,400);C3D_FVUnifSet(GPU_VERTEX_SHADER,r->selector_location,0,0,0,0);C3D_TexBind(0,&r->colour1);
    for(unsigned i=0;i<d->batch_count;i++){
        const MwOpaqueCarMaterialBatch *b=d->batches+i;uniforms(r,b);C3D_TexBind(1,b->base);C3D_TexBind(2,b->environment);
        diffuse();C3D_DrawArrays(GPU_TRIANGLES,(int)b->first,(int)b->count);
        highlights(b);C3D_DrawArrays(GPU_TRIANGLES,(int)b->first,(int)b->count);
    }
    neutral(r);return true;
}
