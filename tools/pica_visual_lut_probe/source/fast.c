/* Full portrait GPU-only filter/conversion/compositor validation. */
#define main capability_main
#include "probe.c"
#undef main
#include "mw_visual_treatment.h"
static MwVisualTreatment treatment;
static unsigned pattern(unsigned x,unsigned y,unsigned c){
    unsigned band=x/40;
    if(band==0)return 0;
    if(band==1)return 255;
    if(band<5)return c==band-2?(y*13)&255:0;
    return (x*(c==0?17:c==1?47:97)+y*(c==0?43:c==1?79:151)+c*29)&255;
}
static void frame_dump(C3D_RenderTarget *target,const char *name){
    unsigned width=target->frameBuf.width,height=target->frameBuf.height,bytes=width*height*4;
    unsigned char *linear=linearAlloc(bytes);assert(linear);
    u32 flags=GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_OUT_TILED(0)|GX_TRANSFER_RAW_COPY(0)|
        GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8)|
        GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO);
    C3D_SyncDisplayTransfer(target->frameBuf.colorBuf,GX_BUFFER_DIM(width,height),(u32 *)linear,GX_BUFFER_DIM(width,height),flags);
    GSPGPU_InvalidateDataCache(linear,bytes);FILE *f=fopen(name,"wb");assert(f);
    assert(fwrite(linear,1,bytes,f)==bytes);assert(!fclose(f));linearFree(linear);
    char rawpath[128];snprintf(rawpath,sizeof(rawpath),"%s.raw",name);
    f=fopen(rawpath,"wb");assert(f);assert(fwrite(target->frameBuf.colorBuf,1,bytes,f)==bytes);assert(!fclose(f));
}
int main(void){
    gfxInitDefault();assert(C3D_Init(C3D_DEFAULT_CMDBUF_SIZE));
    unsigned char profile[524];FILE *f=fopen("sdmc:/pica-composite-profiles.bin","rb");assert(f);
    assert(fread(profile,1,sizeof(profile),f)==sizeof(profile));fclose(f);
    MwOriginalVisualConstants constants;memcpy(&constants,profile+512,12);
    assert(mw_visual_treatment_open(&treatment,&constants,profile,profile+256));
    C3D_Tex source,pattern_texture;assert(C3D_TexInitVRAM(&source,256,512,GPU_RGBA8));
    C3D_TexSetFilter(&source,GPU_NEAREST,GPU_NEAREST);C3D_TexSetWrap(&source,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
    C3D_RenderTarget *source_target=C3D_RenderTargetCreateFromTex(&source,GPU_TEXFACE_2D,0,-1);assert(source_target);
    C3D_RenderTarget *display=C3D_RenderTargetCreate(240,400,GPU_RB_RGBA8,-1);assert(display);
    assert(C3D_TexInit(&pattern_texture,256,512,GPU_RGBA8));
    static const unsigned morton[8]={0,1,4,5,16,17,20,21};
    for(unsigned my=0;my<512;my++)for(unsigned x=0;x<256;x++){
        unsigned at=(((my/8)*32+x/8)*64+morton[x&7]+2*morton[my&7])*4;
        unsigned char *p=(unsigned char *)pattern_texture.data+at;p[0]=255;
        for(unsigned c=0;c<3;c++)p[3-c]=(unsigned char)pattern(x,511-my,c);
    }
    C3D_TexFlush(&pattern_texture);C3D_TexSetFilter(&pattern_texture,GPU_NEAREST,GPU_NEAREST);
    C3D_TexSetWrap(&pattern_texture,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
    DVLB_s *shader=DVLB_ParseFile((u32 *)probe_shbin,probe_shbin_size);assert(shader);
    shaderProgram_s program;assert(R_SUCCEEDED(shaderProgramInit(&program)));
    assert(R_SUCCEEDED(shaderProgramSetVsh(&program,&shader->DVLE[0])));
    const Vertex active[]={
        {-1,-1,-.5f,0,0},{1,-1,-.5f,240.f/256,0},{-1,1,-.5f,0,400.f/512},
        {-1,1,-.5f,0,400.f/512},{1,-1,-.5f,240.f/256,0},{1,1,-.5f,240.f/256,400.f/512}};
    Vertex *gpu=linearAlloc(sizeof(active));assert(gpu);memcpy(gpu,active,sizeof(active));GSPGPU_FlushDataCache(gpu,sizeof(active));
    C3D_AttrInfo attributes;AttrInfo_Init(&attributes);AttrInfo_AddLoader(&attributes,0,GPU_FLOAT,3);AttrInfo_AddLoader(&attributes,1,GPU_FLOAT,2);
    C3D_BufInfo buffers;BufInfo_Init(&buffers);assert(BufInfo_Add(&buffers,gpu,sizeof(Vertex),2,0x10)>=0);
    unsigned frame=0;
    while(aptMainLoop()){
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C3D_RenderTargetClear(source_target,C3D_CLEAR_COLOR,0,0);
        C3D_RenderTargetClear(treatment.filtered_target,C3D_CLEAR_COLOR,0,0);
        C3D_RenderTargetClear(treatment.intensity_target,C3D_CLEAR_COLOR,0,0);
        C3D_RenderTargetClear(display,C3D_CLEAR_COLOR,0,0);
        C3D_FrameDrawOn(source_target);C3D_SetViewport(0,0,240,400);C3D_BindProgram(&program);
        C3D_SetAttrInfo(&attributes);C3D_SetBufInfo(&buffers);C3D_LightEnvBind(NULL);C3D_TexEnvBufUpdate(C3D_Both,0);
        for(unsigned stage=0;stage<6;stage++)C3D_TexEnvInit(C3D_GetTexEnv(stage));
        C3D_TexEnvSrc(C3D_GetTexEnv(0),C3D_Both,GPU_TEXTURE0,0,0);C3D_TexEnvFunc(C3D_GetTexEnv(0),C3D_Both,GPU_REPLACE);
        C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_CullFace(GPU_CULL_NONE);C3D_AlphaTest(false,GPU_ALWAYS,0);
        C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
        C3D_TexBind(0,&pattern_texture);C3D_TexBind(1,&pattern_texture);C3D_TexBind(2,&pattern_texture);C3D_DrawArrays(GPU_TRIANGLES,0,6);
        assert(mw_visual_treatment_apply(&treatment,&source,display));C3D_FrameEnd(0);
        if(++frame==16){
            C3D_FrameSync();frame_dump(source_target,"sdmc:/pica-fast-scene.bin");
            frame_dump(treatment.filtered_target,"sdmc:/pica-fast-filter.bin");
            frame_dump(treatment.intensity_target,"sdmc:/pica-fast-intensity.bin");
            frame_dump(display,"sdmc:/pica-fast-output.bin");break;
        }
    }
    C3D_FrameSync();mw_visual_treatment_close(&treatment);C3D_RenderTargetDelete(source_target);C3D_RenderTargetDelete(display);
    C3D_TexDelete(&source);C3D_TexDelete(&pattern_texture);linearFree(gpu);shaderProgramFree(&program);DVLB_Free(shader);C3D_Fini();gfxExit();return 0;
}
