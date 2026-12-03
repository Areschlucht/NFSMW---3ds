#include "mw_visual_treatment.h"
#include "visual_treatment_shbin.h"
#include <string.h>

typedef struct {float x,y,z,u,v;} TreatmentVertex;
static const TreatmentVertex quad[]={
    {-1,-1,-.5f,0,1},{1,-1,-.5f,240.f/256,1},{-1,1,-.5f,0,1-400.f/512},
    {-1,1,-.5f,0,1-400.f/512},{1,-1,-.5f,240.f/256,1},{1,1,-.5f,240.f/256,1-400.f/512}
};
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
    if(t->scene_ready)C3D_TexDelete(&t->scene);
    if(t->intensity_ready)C3D_TexDelete(&t->intensity);
    if(t->vertices)linearFree(t->vertices);
    if(t->program_ready)shaderProgramFree(&t->program);
    if(t->shader)DVLB_Free(t->shader);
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
    t->vertices=linearAlloc(sizeof(quad));if(!t->vertices)goto failed;
    memcpy(t->vertices,quad,sizeof(quad));GSPGPU_FlushDataCache(t->vertices,sizeof(quad));
    AttrInfo_Init(&t->attributes);AttrInfo_AddLoader(&t->attributes,0,GPU_FLOAT,3);AttrInfo_AddLoader(&t->attributes,1,GPU_FLOAT,2);
    BufInfo_Init(&t->buffers);
    if(BufInfo_Add(&t->buffers,t->vertices,sizeof(TreatmentVertex),2,0x10)<0)goto failed;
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
        C3D_TexBind(1,NULL);C3D_LightEnvBind(NULL);C3D_TexEnvBufUpdate(C3D_Both,0);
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
