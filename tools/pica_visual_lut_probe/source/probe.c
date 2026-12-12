/* Isolated byte-ramp capability probe. No original game assets are used. */
#include <3ds.h>
#include <citro3d.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "probe_shbin.h"
typedef struct {float x,y,z,u,v;} Vertex;
static const Vertex vertices[]={
    {-1,-1,-.5f,0,0},{1,-1,-.5f,1,0},{-1,1,-.5f,0,1},
    {-1,1,-.5f,0,1},{1,-1,-.5f,1,0},{1,1,-.5f,1,1}
};
static unsigned component(unsigned input,unsigned channel){
    return channel==0?(input*73+19)%256:channel==1?255-input:85;
}
static void set_luts(C3D_LightLut luts[3],const unsigned char *response){
    for(unsigned channel=0;channel<3;channel++)for(unsigned input=0;input<256;input++){
        unsigned value=response?(channel<2?response[channel*256+input]:85):component(input,channel);
        unsigned encoded=value==255?4095:((value*4+1)*4095+1019)/1020;
        luts[channel].data[(input-128)&255]=encoded;
    }
}
static void bind_luts(C3D_LightEnv *environment,C3D_LightLut luts[3]){
    C3D_LightEnvLut(environment,GPU_LUT_RR,GPU_LUTINPUT_LN,true,luts);
    C3D_LightEnvLut(environment,GPU_LUT_RG,GPU_LUTINPUT_LN,true,luts+1);
    C3D_LightEnvLut(environment,GPU_LUT_RB,GPU_LUTINPUT_LN,true,luts+2);
}
static void dump(C3D_RenderTarget *target,const char *name){
    unsigned bytes=256*8*4;unsigned char *linear=linearAlloc(bytes);assert(linear);
    const u32 flags=GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_OUT_TILED(0)|GX_TRANSFER_RAW_COPY(0)|
        GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8)|
        GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO);
    C3D_SyncDisplayTransfer(target->frameBuf.colorBuf,GX_BUFFER_DIM(256,8),
        (u32 *)linear,GX_BUFFER_DIM(256,8),flags);
    GSPGPU_InvalidateDataCache(linear,bytes);
    FILE *f=fopen(name,"wb");assert(f);
    assert(fwrite(linear,1,bytes,f)==bytes);assert(!fclose(f));linearFree(linear);
    char rawpath[128];snprintf(rawpath,sizeof(rawpath),"%s.raw",name);
    f=fopen(rawpath,"wb");assert(f);
    assert(fwrite(target->frameBuf.colorBuf,1,bytes,f)==bytes);assert(!fclose(f));
    f=fopen("sdmc:/pica-lut-probe.txt","w");assert(f);
    fprintf(f,"width=256 height=8 format=ABGR8 signedLN delta=0 channels=73i+19,255-i,85\n");fclose(f);
}
int main(void){
    gfxInitDefault();assert(C3D_Init(C3D_DEFAULT_CMDBUF_SIZE));
    C3D_RenderTarget *target=C3D_RenderTargetCreate(256,8,GPU_RB_RGBA8,-1);assert(target);
    DVLB_s *shader=DVLB_ParseFile((u32 *)probe_shbin,probe_shbin_size);assert(shader);
    shaderProgram_s program;assert(R_SUCCEEDED(shaderProgramInit(&program)));
    assert(R_SUCCEEDED(shaderProgramSetVsh(&program,&shader->DVLE[0])));C3D_BindProgram(&program);
    C3D_AttrInfo attributes;AttrInfo_Init(&attributes);AttrInfo_AddLoader(&attributes,0,GPU_FLOAT,3);
    AttrInfo_AddLoader(&attributes,1,GPU_FLOAT,2);C3D_SetAttrInfo(&attributes);
    Vertex *gpu=linearAlloc(sizeof(vertices));assert(gpu);memcpy(gpu,vertices,sizeof(vertices));
    GSPGPU_FlushDataCache(gpu,sizeof(vertices));C3D_BufInfo buffers;BufInfo_Init(&buffers);
    assert(BufInfo_Add(&buffers,gpu,sizeof(Vertex),2,0x10)>=0);C3D_SetBufInfo(&buffers);
    C3D_Tex ramp;assert(C3D_TexInit(&ramp,256,8,GPU_RGBA8));
    static const unsigned morton[8]={0,1,4,5,16,17,20,21};
    for(unsigned y=0;y<8;y++)for(unsigned x=0;x<256;x++){
        unsigned offset=((x/8)*64+morton[x&7]+2*morton[y])*4;
        unsigned char *p=(unsigned char *)ramp.data+offset;p[0]=255;p[1]=p[2]=p[3]=(unsigned char)x;
    }
    C3D_TexFlush(&ramp);C3D_TexSetFilter(&ramp,GPU_NEAREST,GPU_NEAREST);
    C3D_TexSetWrap(&ramp,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);C3D_TexBind(0,&ramp);
    C3D_LightEnv environment;C3D_LightEnvInit(&environment);
    C3D_Material material={.specular1={1,1,1}};C3D_LightEnvMaterial(&environment,&material);
    C3D_LightEnvAmbient(&environment,0,0,0);C3D_LightEnvBumpMode(&environment,GPU_BUMP_AS_BUMP);
    C3D_LightEnvBumpSel(&environment,0);C3D_LightEnvBumpNormalZ(&environment,true);
    C3D_LightEnvClampHighlights(&environment,false);
    C3D_LightLut luts[3];
    set_luts(luts,NULL);bind_luts(&environment,luts);
    unsigned char responses[5][512];bool source_responses=false;
    FILE *source=fopen("sdmc:/pica-source-responses.bin","rb");
    if(source){source_responses=fread(responses,1,sizeof(responses),source)==sizeof(responses)&&fgetc(source)==EOF;fclose(source);}
    C3D_Light light;assert(C3D_LightInit(&light,&environment)>=0);
    C3D_FVec direction=FVec4_New(0,0,1,0);C3D_LightPosition(&light,&direction);
    C3D_LightAmbient(&light,0,0,0);C3D_LightDiffuse(&light,0,0,0);
    C3D_LightSpecular0(&light,0,0,0);C3D_LightSpecular1(&light,1,1,1);
    C3D_LightGeoFactor(&light,0,false);C3D_LightGeoFactor(&light,1,false);
    C3D_LightSpotEnable(&light,false);C3D_LightDistAttnEnable(&light,false);
    C3D_LightEnvBind(&environment);
    for(unsigned stage=0;stage<6;stage++)C3D_TexEnvInit(C3D_GetTexEnv(stage));
    C3D_TexEnvSrc(C3D_GetTexEnv(0),C3D_Both,GPU_FRAGMENT_SECONDARY_COLOR,0,0);
    C3D_TexEnvFunc(C3D_GetTexEnv(0),C3D_Both,GPU_REPLACE);
    C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_CullFace(GPU_CULL_NONE);
    C3D_AlphaTest(false,GPU_ALWAYS,0);
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
    unsigned frame=0;
    while(aptMainLoop()){
        hidScanInput();if(hidKeysDown()&KEY_START)break;
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);C3D_FrameDrawOn(target);
        C3D_RenderTargetClear(target,C3D_CLEAR_COLOR,0,0);C3D_DrawArrays(GPU_TRIANGLES,0,6);C3D_FrameEnd(0);
        ++frame;
        if(frame==16){
            C3D_FrameSync();dump(target,"sdmc:/pica-lut-probe-linear.bin");
            C3D_LightEnvBind(NULL);
            for(unsigned stage=0;stage<6;stage++)C3D_TexEnvInit(C3D_GetTexEnv(stage));
            C3D_TexEnvSrc(C3D_GetTexEnv(0),C3D_Both,GPU_TEXTURE0,0,0);
            C3D_TexEnvFunc(C3D_GetTexEnv(0),C3D_Both,GPU_REPLACE);
        }else if(frame==32){
            C3D_FrameSync();dump(target,"sdmc:/pica-lut-probe-neutral.bin");
            C3D_LightEnvBind(&environment);
            for(unsigned stage=0;stage<6;stage++)C3D_TexEnvInit(C3D_GetTexEnv(stage));
            C3D_TexEnvSrc(C3D_GetTexEnv(0),C3D_Both,GPU_FRAGMENT_SECONDARY_COLOR,0,0);
            C3D_TexEnvFunc(C3D_GetTexEnv(0),C3D_Both,GPU_REPLACE);
        }else if(frame==48){
            C3D_FrameSync();dump(target,"sdmc:/pica-lut-probe-restored.bin");
            if(!source_responses)break;
            set_luts(luts,responses[0]);bind_luts(&environment,luts);
        }else if(frame>48&&frame%16==0){
            unsigned index=(frame-64)/16;char path[96];
            snprintf(path,sizeof(path),"sdmc:/pica-lut-source-%u.bin",index);
            C3D_FrameSync();dump(target,path);
            if(index==4)break;
            set_luts(luts,responses[index+1]);bind_luts(&environment,luts);
        }
    }
    C3D_FrameSync();C3D_LightEnvBind(NULL);C3D_TexDelete(&ramp);linearFree(gpu);
    C3D_RenderTargetDelete(target);shaderProgramFree(&program);DVLB_Free(shader);C3D_Fini();gfxExit();return 0;
}
