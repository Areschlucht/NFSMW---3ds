#include "mw_visual_treatment.h"
#include "visual_treatment_shbin.h"
#include "visual_copy_filter_shbin.h"
#include <string.h>

typedef struct {float x,y,z,u,v;} TreatmentVertex;
static const TreatmentVertex quad[]={
    {-1,-1,-.5f,0,1-400.f/512},{1,-1,-.5f,240.f/256,1-400.f/512},{-1,1,-.5f,0,1},
    {-1,1,-.5f,0,1},{1,-1,-.5f,240.f/256,1-400.f/512},{1,1,-.5f,240.f/256,1}
};
/* Render-to-texture framebuffer coordinates occupy the texture's lower
   physical viewport. Its sampler V follows physical Y directly. */
static const TreatmentVertex fast_quad[]={
    {-1,-1,-.5f,0,0},{1,-1,-.5f,240.f/256,0},{-1,1,-.5f,0,400.f/512},
    {-1,1,-.5f,0,400.f/512},{1,-1,-.5f,240.f/256,0},{1,1,-.5f,240.f/256,400.f/512}
};
#define FILTER_BAND(x0,x1,u0,u1) \
    {x0,-1,-.5f,u0,0},{x1,-1,-.5f,u1,0},{x0,1,-.5f,u0,400.f/512}, \
    {x0,1,-.5f,u0,400.f/512},{x1,-1,-.5f,u1,0},{x1,1,-.5f,u1,400.f/512}
/* Splitting the first/last pixel bands makes the vertex-shader edge clamp
   exact for nearest pixel-centre samples. Clamping only the large quad's
   endpoints would incorrectly compress every sample coordinate. */
static const TreatmentVertex filter_quad[]={
    FILTER_BAND(-1,-1+2.f/240,0,1.f/256),
    FILTER_BAND(-1+2.f/240,1-2.f/240,1.f/256,239.f/256),
    FILTER_BAND(1-2.f/240,1,239.f/256,240.f/256)
};
#undef FILTER_BAND
static u32 constant(const unsigned char *p)
{return p[0]|(u32)p[1]<<8|(u32)p[2]<<16|(u32)p[3]<<24;}

static void compositor(const MwOriginalVisualConstants *k)
{
    for(unsigned stage=0;stage<6;stage++)C3D_TexEnvInit(C3D_GetTexEnv(stage));
    C3D_TexEnvBufUpdate(C3D_RGB,1<<2);C3D_TexEnvBufUpdate(C3D_Alpha,0);C3D_TexEnvBufColor(0);
    C3D_TexEnv *e=C3D_GetTexEnv(0);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE1,0,0);C3D_TexEnvFunc(e,C3D_RGB,GPU_REPLACE);
    C3D_TexEnvSrc(e,C3D_Alpha,GPU_TEXTURE1,GPU_CONSTANT,0);C3D_TexEnvFunc(e,C3D_Alpha,GPU_MODULATE);
    C3D_TexEnvColor(e,constant(k->glow));C3D_TexEnvScale(e,C3D_Alpha,GPU_TEVSCALE_2);
    e=C3D_GetTexEnv(1);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0,GPU_PREVIOUS,GPU_CONSTANT);
    C3D_TexEnvFunc(e,C3D_RGB,GPU_INTERPOLATE);C3D_TexEnvColor(e,constant(k->desaturation));
    e=C3D_GetTexEnv(2);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_FRAGMENT_SECONDARY_COLOR,0);
    C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_R,0);C3D_TexEnvFunc(e,C3D_RGB,GPU_MODULATE);
    e=C3D_GetTexEnv(3);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_CONSTANT,GPU_PREVIOUS,GPU_FRAGMENT_SECONDARY_COLOR);
    C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_ALPHA,GPU_TEVOP_RGB_SRC_G);
    C3D_TexEnvFunc(e,C3D_RGB,GPU_INTERPOLATE);C3D_TexEnvColor(e,constant(k->tint));
    e=C3D_GetTexEnv(4);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_PREVIOUS_BUFFER,0);C3D_TexEnvFunc(e,C3D_RGB,GPU_ADD);
    e=C3D_GetTexEnv(5);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_PREVIOUS_BUFFER,GPU_TEXTURE0);C3D_TexEnvFunc(e,C3D_RGB,GPU_INTERPOLATE);
}

void mw_visual_treatment_close(MwVisualTreatment *t)
{
    if(!t)return;
    C3D_FrameSync();
    if(t->ready)C3D_LightEnvBind(NULL);
    if(t->filtered_target)C3D_RenderTargetDelete(t->filtered_target);
    if(t->intensity_target)C3D_RenderTargetDelete(t->intensity_target);
    if(t->filtered_ready)C3D_TexDelete(&t->filtered_gpu);
    if(t->gpu_intensity_ready)C3D_TexDelete(&t->intensity_gpu);
    if(t->scene_ready)C3D_TexDelete(&t->scene);
    if(t->intensity_ready)C3D_TexDelete(&t->intensity);
    if(t->vertices)linearFree(t->vertices);
    if(t->program_ready)shaderProgramFree(&t->program);
    if(t->filter_program_ready)shaderProgramFree(&t->filter_program);
    if(t->shader)DVLB_Free(t->shader);
    if(t->filter_shader)DVLB_Free(t->filter_shader);
    memset(t,0,sizeof(*t));
}

bool mw_visual_treatment_open(MwVisualTreatment *t,const MwOriginalVisualConstants *k,
    const unsigned char black[256],const unsigned char colour[256])
{
    if(!t||!k||!black||!colour||t->ready||t->shader||t->program_ready||t->scene_ready||t->intensity_ready||t->vertices)return false;
    memset(t,0,sizeof(*t));t->constants=*k;
    t->shader=DVLB_ParseFile((u32 *)visual_treatment_shbin,visual_treatment_shbin_size);
    if(!t->shader||!t->shader->numDVLE||R_FAILED(shaderProgramInit(&t->program)))goto failed;
    t->program_ready=true;
    if(R_FAILED(shaderProgramSetVsh(&t->program,&t->shader->DVLE[0])))goto failed;
    t->filter_shader=DVLB_ParseFile((u32 *)visual_copy_filter_shbin,visual_copy_filter_shbin_size);
    if(!t->filter_shader||!t->filter_shader->numDVLE||R_FAILED(shaderProgramInit(&t->filter_program)))goto failed;
    t->filter_program_ready=true;
    if(R_FAILED(shaderProgramSetVsh(&t->filter_program,&t->filter_shader->DVLE[0])))goto failed;
    if(!C3D_TexInit(&t->scene,256,512,GPU_RGBA8))goto failed;
    t->scene_ready=true;
    if(!C3D_TexInit(&t->intensity,256,512,GPU_RGBA8))goto failed;
    t->intensity_ready=true;
    C3D_Tex *textures[]={&t->scene,&t->intensity};
    for(unsigned i=0;i<2;i++){
        memset(textures[i]->data,0,textures[i]->size);C3D_TexFlush(textures[i]);
        C3D_TexSetFilter(textures[i],GPU_NEAREST,GPU_NEAREST);
        C3D_TexSetWrap(textures[i],GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
    }
    t->vertices=linearAlloc(sizeof(quad)+sizeof(fast_quad)+sizeof(filter_quad));if(!t->vertices)goto failed;
    memcpy(t->vertices,quad,sizeof(quad));memcpy((unsigned char *)t->vertices+sizeof(quad),fast_quad,sizeof(fast_quad));
    memcpy((unsigned char *)t->vertices+sizeof(quad)+sizeof(fast_quad),filter_quad,sizeof(filter_quad));
    GSPGPU_FlushDataCache(t->vertices,sizeof(quad)+sizeof(fast_quad)+sizeof(filter_quad));
    AttrInfo_Init(&t->attributes);AttrInfo_AddLoader(&t->attributes,0,GPU_FLOAT,3);AttrInfo_AddLoader(&t->attributes,1,GPU_FLOAT,2);
    BufInfo_Init(&t->buffers);
    if(BufInfo_Add(&t->buffers,t->vertices,sizeof(TreatmentVertex),2,0x10)<0)goto failed;
    BufInfo_Init(&t->fast_buffers);
    if(BufInfo_Add(&t->fast_buffers,(unsigned char *)t->vertices+sizeof(quad),sizeof(TreatmentVertex),2,0x10)<0)goto failed;
    BufInfo_Init(&t->filter_buffers);
    if(BufInfo_Add(&t->filter_buffers,(unsigned char *)t->vertices+sizeof(quad)+sizeof(fast_quad),sizeof(TreatmentVertex),2,0x10)<0)goto failed;
    if(!C3D_TexInitVRAM(&t->filtered_gpu,256,512,GPU_RGBA8))goto failed;
    t->filtered_ready=true;
    if(!C3D_TexInitVRAM(&t->intensity_gpu,256,512,GPU_RGBA8))goto failed;
    t->gpu_intensity_ready=true;
    t->filtered_target=C3D_RenderTargetCreateFromTex(&t->filtered_gpu,GPU_TEXFACE_2D,0,-1);
    t->intensity_target=C3D_RenderTargetCreateFromTex(&t->intensity_gpu,GPU_TEXFACE_2D,0,-1);
    if(!t->filtered_target||!t->intensity_target)goto failed;
    C3D_Tex *gpu_textures[]={&t->filtered_gpu,&t->intensity_gpu};
    for(unsigned i=0;i<2;i++){
        C3D_TexSetFilter(gpu_textures[i],GPU_NEAREST,GPU_NEAREST);
        C3D_TexSetWrap(gpu_textures[i],GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
    }
    C3D_LightEnvInit(&t->environment);
    C3D_Material material={.specular1={1,1,1}};C3D_LightEnvMaterial(&t->environment,&material);
    C3D_LightEnvAmbient(&t->environment,0,0,0);C3D_LightEnvBumpMode(&t->environment,GPU_BUMP_AS_BUMP);
    C3D_LightEnvBumpSel(&t->environment,1);C3D_LightEnvBumpNormalZ(&t->environment,true);
    C3D_LightEnvClampHighlights(&t->environment,false);
    for(unsigned channel=0;channel<3;channel++)for(unsigned input=0;input<256;input++){
        unsigned value=channel==0?black[input]:channel==1?colour[input]:85;
        t->responses[channel].data[(input-128)&255]=value==255?4095:((value*4+1)*4095+1019)/1020;
    }
    C3D_LightEnvLut(&t->environment,GPU_LUT_RR,GPU_LUTINPUT_LN,true,t->responses);
    C3D_LightEnvLut(&t->environment,GPU_LUT_RG,GPU_LUTINPUT_LN,true,t->responses+1);
    C3D_LightEnvLut(&t->environment,GPU_LUT_RB,GPU_LUTINPUT_LN,true,t->responses+2);
    if(C3D_LightInit(&t->light,&t->environment)<0)goto failed;
    C3D_FVec direction=FVec4_New(0,0,1,0);C3D_LightPosition(&t->light,&direction);
    C3D_LightAmbient(&t->light,0,0,0);C3D_LightDiffuse(&t->light,0,0,0);
    C3D_LightSpecular0(&t->light,0,0,0);C3D_LightSpecular1(&t->light,1,1,1);
    C3D_LightGeoFactor(&t->light,0,false);C3D_LightGeoFactor(&t->light,1,false);
    C3D_LightSpotEnable(&t->light,false);C3D_LightDistAttnEnable(&t->light,false);
    t->ready=true;return true;
failed:mw_visual_treatment_close(t);return false;
}

static bool draw(MwVisualTreatment *t,C3D_RenderTarget *target,
    const unsigned char *scene,const unsigned char *intensity,bool copy)
{
    if(!t||!t->ready||!target||!scene||(!copy&&!intensity)||target->frameBuf.width!=240||target->frameBuf.height!=400)return false;
    static const unsigned morton[8]={0,1,4,5,16,17,20,21};
    unsigned char *scene_texels=t->scene.data,*intensity_texels=t->intensity.data;
    for(unsigned py=0;py<400;py++)for(unsigned px=0;px<240;px++){
        unsigned at=(((py/8)*32+px/8)*64+morton[px&7]+2*morton[py&7])*4;
        memcpy(scene_texels+at,scene+(py*240+px)*4,4);
        if(!copy){
            unsigned char value=intensity[px*400+py];
            intensity_texels[at]=intensity_texels[at+1]=intensity_texels[at+2]=intensity_texels[at+3]=value;
        }
    }
    /* Every active physical row is complete; untouched lower padding stays
       zero from open. GPU data is already quantized, nearest texel sampling. */
    GSPGPU_FlushDataCache(t->scene.data,400*256*4);
    if(!copy)GSPGPU_FlushDataCache(t->intensity.data,400*256*4);
    if(!C3D_FrameDrawOn(target))return false;
    C3D_BindProgram(&t->program);C3D_SetAttrInfo(&t->attributes);C3D_SetBufInfo(&t->buffers);
    C3D_TexBind(0,&t->scene);
    if(copy){
        C3D_TexBind(1,&t->scene);C3D_LightEnvBind(NULL);C3D_TexEnvBufUpdate(C3D_Both,0);
        for(unsigned stage=0;stage<6;stage++)C3D_TexEnvInit(C3D_GetTexEnv(stage));
        C3D_TexEnvSrc(C3D_GetTexEnv(0),C3D_Both,GPU_TEXTURE0,0,0);
        C3D_TexEnvFunc(C3D_GetTexEnv(0),C3D_Both,GPU_REPLACE);
    }else{
        C3D_TexBind(1,&t->intensity);C3D_LightEnvBind(&t->environment);compositor(&t->constants);
    }
    C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_CullFace(GPU_CULL_NONE);C3D_AlphaTest(false,GPU_ALWAYS,0);
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
    C3D_DrawArrays(GPU_TRIANGLES,0,6);
    C3D_LightEnvBind(NULL);C3D_TexEnvBufUpdate(C3D_Both,0);return true;
}
bool mw_visual_treatment_draw(MwVisualTreatment *t,C3D_RenderTarget *target,
    const unsigned char *scene,const unsigned char *intensity)
{return draw(t,target,scene,intensity,false);}
bool mw_visual_treatment_draw_copy(MwVisualTreatment *t,C3D_RenderTarget *target,const unsigned char *scene)
{return draw(t,target,scene,NULL,true);}

static void reset_pass(void)
{
    C3D_LightEnvBind(NULL);C3D_TexEnvBufUpdate(C3D_Both,0);
    for(unsigned stage=0;stage<6;stage++)C3D_TexEnvInit(C3D_GetTexEnv(stage));
    C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_CullFace(GPU_CULL_NONE);C3D_AlphaTest(false,GPU_ALWAYS,0);
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
}
static void copy_filter(void)
{
    /* Closest byte coefficients to the source12/64,26/64,12/64 on PICA's
       normalized255 combiner. Quantization differences are measured in the
       isolated full-frame probe; this is not an exact GX copy instruction. */
    C3D_TexEnv *e=C3D_GetTexEnv(0);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0,GPU_CONSTANT,0);C3D_TexEnvFunc(e,C3D_RGB,GPU_MODULATE);C3D_TexEnvColor(e,0xff303030);
    e=C3D_GetTexEnv(1);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE1,GPU_CONSTANT,GPU_PREVIOUS);C3D_TexEnvFunc(e,C3D_RGB,GPU_MULTIPLY_ADD);C3D_TexEnvColor(e,0xff686868);
    e=C3D_GetTexEnv(2);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE2,GPU_CONSTANT,GPU_PREVIOUS);C3D_TexEnvFunc(e,C3D_RGB,GPU_MULTIPLY_ADD);C3D_TexEnvColor(e,0xff303030);
}
static void intensity_copy(void)
{
    /* Source(66R+129G+25B)/256+16, mapped to nearest PICA byte gains. */
    static const GPU_TEVOP_RGB component[]={GPU_TEVOP_RGB_SRC_R,GPU_TEVOP_RGB_SRC_G,GPU_TEVOP_RGB_SRC_B};
    static const u32 gain[]={0xff424242,0xff808080,0xff191919};
    for(unsigned stage=0;stage<3;stage++){
        C3D_TexEnv *e=C3D_GetTexEnv(stage);
        C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0,GPU_CONSTANT,GPU_PREVIOUS);
        C3D_TexEnvOpRgb(e,component[stage],GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_COLOR);
        C3D_TexEnvFunc(e,C3D_RGB,stage?GPU_MULTIPLY_ADD:GPU_MODULATE);C3D_TexEnvColor(e,gain[stage]);
    }
    C3D_TexEnv *e=C3D_GetTexEnv(3);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_CONSTANT,0);C3D_TexEnvFunc(e,C3D_RGB,GPU_ADD);C3D_TexEnvColor(e,0xff101010);
    e=C3D_GetTexEnv(4);
    C3D_TexEnvSrc(e,C3D_Alpha,GPU_PREVIOUS,0,0);C3D_TexEnvOpAlpha(e,GPU_TEVOP_A_SRC_R,0,0);C3D_TexEnvFunc(e,C3D_Alpha,GPU_REPLACE);
}
bool mw_visual_treatment_apply(MwVisualTreatment *t,const C3D_Tex *scene,C3D_RenderTarget *display)
{
    if(!t||!t->ready||!scene||!scene->data||scene->width!=256||scene->height!=512||!display||
       display->frameBuf.width!=240||display->frameBuf.height!=400||scene->data==t->filtered_gpu.data||scene->data==t->intensity_gpu.data)return false;
    if(!C3D_FrameDrawOn(t->filtered_target))return false;
    C3D_SetViewport(0,0,240,400);C3D_BindProgram(&t->filter_program);C3D_SetAttrInfo(&t->attributes);C3D_SetBufInfo(&t->filter_buffers);
    reset_pass();copy_filter();
    C3D_TexBind(0,(C3D_Tex *)scene);C3D_TexBind(1,(C3D_Tex *)scene);C3D_TexBind(2,(C3D_Tex *)scene);
    C3D_DrawArrays(GPU_TRIANGLES,0,18);
    if(!C3D_FrameDrawOn(t->intensity_target))return false;
    C3D_SetViewport(0,0,240,400);C3D_BindProgram(&t->program);C3D_SetBufInfo(&t->fast_buffers);reset_pass();intensity_copy();
    /* Citro3D 1.7.1 dereferences units 1/2 even when their TEV inputs are
       unused. Keep live 2D textures bound; NULL is supported only on unit 0. */
    C3D_TexBind(0,&t->filtered_gpu);C3D_TexBind(1,&t->filtered_gpu);C3D_TexBind(2,&t->filtered_gpu);C3D_DrawArrays(GPU_TRIANGLES,0,6);
    if(!C3D_FrameDrawOn(display))return false;
    C3D_BindProgram(&t->program);reset_pass();compositor(&t->constants);
    C3D_TexBind(0,(C3D_Tex *)scene);C3D_TexBind(1,&t->intensity_gpu);C3D_LightEnvBind(&t->environment);
    C3D_DrawArrays(GPU_TRIANGLES,0,6);C3D_LightEnvBind(NULL);C3D_TexEnvBufUpdate(C3D_Both,0);return true;
}
