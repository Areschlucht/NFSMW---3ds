/* Isolated six-stage PICA graph. Source profiles remain private SD inputs. */
#define main capability_main
#include "probe.c"
#undef main

static u32 rgba_constant(const unsigned char *p){
    return p[0]|(u32)p[1]<<8|(u32)p[2]<<16|(u32)p[3]<<24;
}
static void compositor(const unsigned char *constants){
    for(unsigned stage=0;stage<6;stage++)C3D_TexEnvInit(C3D_GetTexEnv(stage));
    C3D_TexEnvBufUpdate(C3D_RGB,1<<2);C3D_TexEnvBufUpdate(C3D_Alpha,0);C3D_TexEnvBufColor(0);
    C3D_TexEnv *e=C3D_GetTexEnv(0);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE1,0,0);C3D_TexEnvFunc(e,C3D_RGB,GPU_REPLACE);
    C3D_TexEnvSrc(e,C3D_Alpha,GPU_TEXTURE1,GPU_CONSTANT,0);C3D_TexEnvFunc(e,C3D_Alpha,GPU_MODULATE);
    C3D_TexEnvColor(e,rgba_constant(constants+8));C3D_TexEnvScale(e,C3D_Alpha,GPU_TEVSCALE_2);
    e=C3D_GetTexEnv(1);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0,GPU_PREVIOUS,GPU_CONSTANT);
    C3D_TexEnvFunc(e,C3D_RGB,GPU_INTERPOLATE);C3D_TexEnvColor(e,rgba_constant(constants));
    e=C3D_GetTexEnv(2);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_FRAGMENT_SECONDARY_COLOR,0);
    C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_R,0);C3D_TexEnvFunc(e,C3D_RGB,GPU_MODULATE);
    e=C3D_GetTexEnv(3);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_CONSTANT,GPU_PREVIOUS,GPU_FRAGMENT_SECONDARY_COLOR);
    C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_ALPHA,GPU_TEVOP_RGB_SRC_G);
    C3D_TexEnvFunc(e,C3D_RGB,GPU_INTERPOLATE);C3D_TexEnvColor(e,rgba_constant(constants+4));
    e=C3D_GetTexEnv(4);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_PREVIOUS_BUFFER,0);C3D_TexEnvFunc(e,C3D_RGB,GPU_ADD);
    e=C3D_GetTexEnv(5);
    C3D_TexEnvSrc(e,C3D_RGB,GPU_PREVIOUS,GPU_PREVIOUS_BUFFER,GPU_TEXTURE0);C3D_TexEnvFunc(e,C3D_RGB,GPU_INTERPOLATE);
}
static unsigned scene_component(unsigned x,unsigned y,unsigned c){
    return (x*(c==0?17:c==1?47:97)+y*(c==0?43:c==1?79:151)+c*29)&255;
}
int main(void){
    gfxInitDefault();assert(C3D_Init(C3D_DEFAULT_CMDBUF_SIZE));
    unsigned char profiles[5][524];FILE *f=fopen("sdmc:/pica-composite-profiles.bin","rb");assert(f);
    assert(fread(profiles,1,sizeof(profiles),f)==sizeof(profiles)&&fgetc(f)==EOF);fclose(f);
    C3D_RenderTarget *target=C3D_RenderTargetCreate(256,8,GPU_RB_RGBA8,-1);assert(target);
    DVLB_s *shader=DVLB_ParseFile((u32 *)probe_shbin,probe_shbin_size);assert(shader);
    shaderProgram_s program;assert(R_SUCCEEDED(shaderProgramInit(&program)));
    assert(R_SUCCEEDED(shaderProgramSetVsh(&program,&shader->DVLE[0])));C3D_BindProgram(&program);
    C3D_AttrInfo attributes;AttrInfo_Init(&attributes);AttrInfo_AddLoader(&attributes,0,GPU_FLOAT,3);
    AttrInfo_AddLoader(&attributes,1,GPU_FLOAT,2);C3D_SetAttrInfo(&attributes);
    Vertex *gpu=linearAlloc(sizeof(vertices));assert(gpu);memcpy(gpu,vertices,sizeof(vertices));
    GSPGPU_FlushDataCache(gpu,sizeof(vertices));C3D_BufInfo buffers;BufInfo_Init(&buffers);
    assert(BufInfo_Add(&buffers,gpu,sizeof(Vertex),2,0x10)>=0);C3D_SetBufInfo(&buffers);
    C3D_Tex textures[2];static const unsigned morton[8]={0,1,4,5,16,17,20,21};
    for(unsigned t=0;t<2;t++){
        assert(C3D_TexInit(textures+t,256,8,GPU_RGBA8));
        for(unsigned y=0;y<8;y++)for(unsigned x=0;x<256;x++){
            unsigned at=((x/8)*64+morton[x&7]+2*morton[y])*4;
            unsigned char *p=(unsigned char *)textures[t].data+at;
            p[0]=t?x:255;for(unsigned c=0;c<3;c++)p[3-c]=(unsigned char)(t?x:scene_component(x,y,c));
        }
        C3D_TexFlush(textures+t);C3D_TexSetFilter(textures+t,GPU_NEAREST,GPU_NEAREST);
        C3D_TexSetWrap(textures+t,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);C3D_TexBind(t,textures+t);
    }
    C3D_LightEnv environment;C3D_LightEnvInit(&environment);
    C3D_Material material={.specular1={1,1,1}};C3D_LightEnvMaterial(&environment,&material);
    C3D_LightEnvAmbient(&environment,0,0,0);C3D_LightEnvBumpMode(&environment,GPU_BUMP_AS_BUMP);
    C3D_LightEnvBumpSel(&environment,1);C3D_LightEnvBumpNormalZ(&environment,true);
    C3D_LightEnvClampHighlights(&environment,false);
    C3D_LightLut luts[3];set_luts(luts,profiles[0]);bind_luts(&environment,luts);
    C3D_Light light;assert(C3D_LightInit(&light,&environment)>=0);
    C3D_FVec direction=FVec4_New(0,0,1,0);C3D_LightPosition(&light,&direction);
    C3D_LightAmbient(&light,0,0,0);C3D_LightDiffuse(&light,0,0,0);
    C3D_LightSpecular0(&light,0,0,0);C3D_LightSpecular1(&light,1,1,1);
    C3D_LightGeoFactor(&light,0,false);C3D_LightGeoFactor(&light,1,false);
    C3D_LightSpotEnable(&light,false);C3D_LightDistAttnEnable(&light,false);C3D_LightEnvBind(&environment);
    C3D_LightEnvBind(NULL);
    for(unsigned stage=0;stage<6;stage++)C3D_TexEnvInit(C3D_GetTexEnv(stage));
    C3D_TexEnvSrc(C3D_GetTexEnv(0),C3D_Both,GPU_TEXTURE0,0,0);
    C3D_TexEnvFunc(C3D_GetTexEnv(0),C3D_Both,GPU_REPLACE);
    C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_CullFace(GPU_CULL_NONE);C3D_AlphaTest(false,GPU_ALWAYS,0);
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
    unsigned frame=0;
    while(aptMainLoop()){
        hidScanInput();if(hidKeysDown()&KEY_START)break;
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);C3D_FrameDrawOn(target);
        C3D_RenderTargetClear(target,C3D_CLEAR_COLOR,0,0);C3D_DrawArrays(GPU_TRIANGLES,0,6);C3D_FrameEnd(0);
        if(++frame%16==0){
            if(frame==16){
                C3D_FrameSync();dump(target,"sdmc:/pica-composite-scene.bin");
                C3D_TexEnvSrc(C3D_GetTexEnv(0),C3D_Both,GPU_TEXTURE1,0,0);continue;
            }
            if(frame==32){
                C3D_FrameSync();dump(target,"sdmc:/pica-composite-intensity.bin");
                C3D_LightEnvBind(&environment);compositor(profiles[0]+512);continue;
            }
            unsigned index=frame/16-3;char path[96];snprintf(path,sizeof(path),"sdmc:/pica-composite-%u.bin",index);
            C3D_FrameSync();dump(target,path);if(index==4)break;
            set_luts(luts,profiles[index+1]);bind_luts(&environment,luts);compositor(profiles[index+1]+512);
        }
    }
    C3D_FrameSync();C3D_LightEnvBind(NULL);C3D_TexEnvBufUpdate(C3D_Both,0);
    for(unsigned t=0;t<2;t++)C3D_TexDelete(textures+t);
    linearFree(gpu);C3D_RenderTargetDelete(target);
    shaderProgramFree(&program);DVLB_Free(shader);C3D_Fini();gfxExit();return 0;
}
