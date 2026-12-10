#include "mw_opaque_car_material_render.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const unsigned morton[8]={0,1,4,5,16,17,20,21};
static MwOpaqueCarMaterialVertex *vertices;
static MwOpaqueCarMaterialBatch batches[8];
static void dump(C3D_RenderTarget *target,const char *name)
{
    C3D_FrameSync();size_t size=(size_t)target->frameBuf.width*target->frameBuf.height*4;
    FILE *f=fopen(name,"wb");assert(f&&fwrite(target->frameBuf.colorBuf,1,size,f)==size&&!fclose(f));
}
static void texture(C3D_Tex *t,bool environment)
{
    assert(C3D_TexInit(t,8,8,GPU_RGBA8));
    const unsigned char values[8]={0,32,64,128,128,192,224,255};
    for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++){
        unsigned at=(morton[x]+2*morton[y])*4;unsigned char *p=(unsigned char *)t->data+at;
        p[0]=255;p[1]=0;p[2]=environment?values[y]:0;p[3]=environment?values[x]:0;
    }
    C3D_TexSetFilter(t,GPU_NEAREST,GPU_NEAREST);C3D_TexSetWrap(t,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);C3D_TexFlush(t);
}
int main(void)
{
    gfxInitDefault();assert(C3D_Init(C3D_DEFAULT_CMDBUF_SIZE));
    C3D_Tex base,environment;texture(&base,false);texture(&environment,true);
    MwOpaqueCarMaterialRender renderer={0};assert(mw_opaque_car_material_render_open(&renderer,&base));
    C3D_RenderTarget *output=C3D_RenderTargetCreate(240,400,GPU_RB_RGBA8,GPU_RB_DEPTH24_STENCIL8);assert(output);
    vertices=linearAlloc(8*6*sizeof(*vertices));assert(vertices);
    static const float normals[4][3]={{-1,0,0},{1,0,0},{0,-1,0},{0,1,0}};
    static const unsigned corner[6]={0,1,2,2,1,3};C3D_Mtx identity;Mtx_Identity(&identity);
    for(unsigned i=0;i<8;i++){
        unsigned column=i%4,row=i/4;
        for(unsigned v=0;v<6;v++){
            unsigned c=corner[v];MwOpaqueCarMaterialVertex *p=vertices+i*6+v;memset(p,0,sizeof(*p));
            p->position[0]=((float)column+(float)(c&1))*.5f-1;
            p->position[1]=(float)row+(float)(c>>1)-1;p->position[2]=-.5f;
            memcpy(p->source_normal,normals[column],sizeof(p->source_normal));p->base_uv[0]=p->base_uv[1]=.5f;
            p->colour0[3]=1;
        }
        batches[i]=(MwOpaqueCarMaterialBatch){.first=i*6,.count=6,.base=&base,.environment=&environment,
            .model_view=identity,.normal_view=identity,.k1_rgba=0x40404000u,.material_enabled=true,.environment_v_flip=row!=0};
    }
    MwOpaqueCarMaterialDraw draw={vertices,48,batches,8,&identity,output};
    for(unsigned frame=0;aptMainLoop()&&frame<4;frame++){
        assert(C3D_FrameBegin(C3D_FRAME_SYNCDRAW));C3D_RenderTargetClear(output,C3D_CLEAR_ALL,0,0);
        assert(mw_opaque_car_material_render_draw(&renderer,&draw));C3D_FrameEnd(0);
    }
    dump(output,"sdmc:/opaque-normal-probe.raw");
    /* A second independent case varies clipW and raster color over every
       triangle. Validate cropped240x400 C1 projective sampling against the
       actual captured C1 texels, not a second CPU interpolation model. */
    memset(&identity,0,sizeof(identity));identity.r[0].c[3]=1;identity.r[1].c[2]=1;
    identity.r[2].c[1]=.5f;identity.r[3].c[1]=-1;
    for(unsigned i=0;i<8;i++){
        batches[i].material_enabled=false;
        for(unsigned v=0;v<6;v++){
            unsigned c=corner[v];float w=(float[]){.5f,1,2,4}[c];MwOpaqueCarMaterialVertex *p=vertices+i*6+v;
            p->position[0]*=w;p->position[1]*=w;p->position[2]=-w;
            for(unsigned channel=0;channel<3;channel++)p->colour1[channel]=(float)((i*5+c*7+channel*13)%48)/255;
            p->colour1[3]=(float)((i*31+c*13)%256)/255;
        }
    }
    for(unsigned frame=0;aptMainLoop()&&frame<4;frame++){
        assert(C3D_FrameBegin(C3D_FRAME_SYNCDRAW));C3D_RenderTargetClear(output,C3D_CLEAR_ALL,0,0);
        assert(mw_opaque_car_material_render_draw(&renderer,&draw));C3D_FrameEnd(0);
    }
    dump(output,"sdmc:/opaque-car-perspective-output.raw");dump(renderer.transport,"sdmc:/opaque-car-perspective-c1.raw");
    mw_opaque_car_material_render_close(&renderer);C3D_RenderTargetDelete(output);linearFree(vertices);C3D_Fini();
    C3D_TexDelete(&base);C3D_TexDelete(&environment);gfxExit();return 0;
}
