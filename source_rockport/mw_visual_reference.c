#include "mw_visual_reference.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { WIDTH=400,HEIGHT=240,PIXELS=WIDTH*HEIGHT,BYTES=PIXELS*4 };
void mw_visual_reference_close(MwVisualReference *v)
{
    if(!v)return;
    if(v->transfer)linearFree(v->transfer);
    free(v->rgba);free(v->intensity);memset(v,0,sizeof(*v));
}
static bool open_profile(MwVisualReference *v,const char *path,bool capture_buffers)
{
    if(!v||v->ready||!path)return false;
    FILE *f=fopen(path,"rb");if(!f)return false;
    unsigned char *data=NULL,*table=NULL;long bytes=0;
    MwOriginalVisualLooks looks;MwOriginalVisualLook look;
    bool ok=!fseek(f,0,SEEK_END)&&(bytes=ftell(f))>0&&bytes<65536&&!fseek(f,0,SEEK_SET);
    if(ok){data=malloc((size_t)bytes);ok=data&&fread(data,1,(size_t)bytes,f)==(size_t)bytes;}
    fclose(f);
    if(ok)ok=mw_original_visual_looks_open(&looks,data,(size_t)bytes)&&
        mw_original_visual_look_select(&looks,2,0,&look)&&mw_original_visual_constants(&look,&v->constants);
    if(ok){table=malloc(MW_VISUAL_LOOK_BYTES);ok=table&&mw_original_visual_lookup(&look,false,false,table,MW_VISUAL_LOOK_BYTES);}
    MwOriginalVisualSampler sampler={MW_VISUAL_CLAMP,MW_VISUAL_CLAMP,true};
    if(ok)ok=mw_original_visual_response(table,MW_VISUAL_LOOK_BYTES,&sampler,v->black,v->colour);
    free(data);free(table);
    if(ok&&capture_buffers){v->transfer=linearAlloc(BYTES);v->rgba=malloc(BYTES);v->intensity=malloc(PIXELS);ok=v->transfer&&v->rgba&&v->intensity;}
    if(!ok){mw_visual_reference_close(v);return false;}
    v->ready=true;return true;
}
bool mw_visual_reference_open(MwVisualReference *v,const char *path)
{return open_profile(v,path,true);}
bool mw_visual_reference_open_profile(MwVisualReference *v,const char *path)
{return open_profile(v,path,false);}
static bool capture(MwVisualReference *v,C3D_RenderTarget *target,bool intensity)
{
    if(!v||!v->ready||!v->transfer||!v->rgba||!v->intensity||!target||target->frameBuf.width!=HEIGHT||target->frameBuf.height!=WIDTH||
       target->frameBuf.colorFmt!=GPU_RB_RGBA8)return false;
    u64 begin=svcGetSystemTick();
    C3D_FrameSplit(0);
    const u32 format=GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_RAW_COPY(0)|
        GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8)|
        GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO);
    C3D_SyncDisplayTransfer(target->frameBuf.colorBuf,GX_BUFFER_DIM(HEIGHT,WIDTH),
        (u32 *)v->transfer,GX_BUFFER_DIM(HEIGHT,WIDTH),format|GX_TRANSFER_OUT_TILED(0));
    GSPGPU_InvalidateDataCache(v->transfer,BYTES);
    if(intensity){
        /* Physical 240x400 buffer is rotated relative to the logical image.
           Transpose so the source vertical filter operates along screen Y.
           Its symmetric taps are independent of the display's axis reversal. */
        for(unsigned y=0;y<HEIGHT;y++)for(unsigned x=0;x<WIDTH;x++){
            const unsigned char *p=v->transfer+(x*HEIGHT+y)*4;
            unsigned char *q=v->rgba+(y*WIDTH+x)*4;
            q[0]=p[3];q[1]=p[2];q[2]=p[1];q[3]=p[0];
        }
        if(!mw_original_visual_intensity_copy(v->rgba,WIDTH*4,WIDTH,HEIGHT,false,true,v->intensity,WIDTH))return false;
    }
    v->milliseconds=(float)(svcGetSystemTick()-begin)*(1000.0f/SYSCLOCK_ARM11);return true;
}
bool mw_visual_reference_capture(MwVisualReference *v,C3D_RenderTarget *target)
{return capture(v,target,true);}
bool mw_visual_reference_apply(MwVisualReference *v,C3D_RenderTarget *target,bool round_trip)
{
    u64 begin=svcGetSystemTick();
    if(!capture(v,target,!round_trip))return false;
    const u32 format=GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_RAW_COPY(0)|
        GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8)|
        GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO);
    if(!round_trip){
        if(!mw_original_visual_frame(&v->constants,v->rgba,WIDTH*4,v->intensity,WIDTH,WIDTH,HEIGHT,
                v->black,v->colour,v->rgba,WIDTH*4))return false;
        for(unsigned y=0;y<HEIGHT;y++)for(unsigned x=0;x<WIDTH;x++){
            const unsigned char *q=v->rgba+(y*WIDTH+x)*4;
            unsigned char *p=v->transfer+(x*HEIGHT+y)*4;
            p[0]=q[3];p[1]=q[2];p[2]=q[1];p[3]=q[0];
        }
    }
    GSPGPU_FlushDataCache(v->transfer,BYTES);
    C3D_SyncDisplayTransfer((u32 *)v->transfer,GX_BUFFER_DIM(HEIGHT,WIDTH),
        target->frameBuf.colorBuf,GX_BUFFER_DIM(HEIGHT,WIDTH),format|GX_TRANSFER_OUT_TILED(1));
    if(round_trip){
        C3D_SyncDisplayTransfer(target->frameBuf.colorBuf,GX_BUFFER_DIM(HEIGHT,WIDTH),
            (u32 *)v->rgba,GX_BUFFER_DIM(HEIGHT,WIDTH),format|GX_TRANSFER_OUT_TILED(0));
        GSPGPU_InvalidateDataCache(v->rgba,BYTES);
        if(memcmp(v->rgba,v->transfer,BYTES))return false;
    }
    v->milliseconds=(float)(svcGetSystemTick()-begin)*(1000.0f/SYSCLOCK_ARM11);return true;
}
