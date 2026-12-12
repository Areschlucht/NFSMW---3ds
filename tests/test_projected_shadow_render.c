#define _POSIX_C_SOURCE 200809L
#include "mw_projected_shadow_render.h"
#include <tex3ds.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static unsigned allocated,textures,draws,flushes;
static bool fail_buffer,fail_linear,dirty;
static unsigned side=8;
static C3D_TexEnv cpu_env,gpu_env;
static C3D_BufInfo *buffer;
static C3D_Mtx uploaded;
static unsigned submitted_indices;
void *linearMemAlign(size_t bytes,size_t alignment)
{if(fail_linear)return NULL;void *p=NULL;assert(!posix_memalign(&p,alignment,bytes));allocated++;return p;}
void linearFree(void *p){assert(p&&allocated);allocated--;free(p);}
void BufInfo_Init(C3D_BufInfo *p){memset(p,0,sizeof(*p));}
int BufInfo_Add(C3D_BufInfo *p,const void *data,ptrdiff_t stride,int n,uint64_t permutation)
{if(fail_buffer)return -1;*p=(C3D_BufInfo){(void *)data,stride,n,permutation};return 0;}
Tex3DS_Texture Tex3DS_TextureImportStdio(FILE *f,C3D_Tex *t,void *unused,bool vram)
{assert(f&&!unused&&!vram);t->data=malloc(256);assert(t->data);t->width=t->height=(uint16_t)side;textures++;return malloc(1);}
void Tex3DS_TextureFree(Tex3DS_Texture p){assert(p);free(p);}
void C3D_TexDelete(C3D_Tex *t){assert(t->data&&textures);free(t->data);t->data=NULL;textures--;}
void C3D_TexSetFilter(C3D_Tex *t,int a,int b){assert(t->data&&a==GPU_LINEAR&&b==GPU_NEAREST);}
void C3D_TexSetWrap(C3D_Tex *t,int a,int b){assert(t->data&&a==GPU_CLAMP_TO_EDGE&&b==GPU_CLAMP_TO_EDGE);}
void GSPGPU_FlushDataCache(void *p,uint32_t bytes){assert(p&&bytes>0);flushes++;}
void C3D_BindProgram(shaderProgram_s *p){assert(p);}
void C3D_SetAttrInfo(C3D_AttrInfo *p){assert(p);}
void C3D_SetBufInfo(C3D_BufInfo *p){assert(p->stride==48&&p->attributes==4&&p->permutation==0x3210);buffer=p;}
void C3D_FVUnifMtx4x4(int type,int id,const C3D_Mtx *m){assert(type==GPU_VERTEX_SHADER&&id>=0&&m);if(id==2)uploaded=*m;}
void C3D_FVUnifSet(int type,int id,float x,float y,float z,float w){assert(type==GPU_VERTEX_SHADER&&id==3&&x==1&&y==0&&z==0&&w==0);}
void C3D_CullFace(int mode){assert(mode==GPU_CULL_NONE);}
void C3D_AlphaTest(bool enabled,int mode,uint8_t reference){assert(!enabled&&mode==GPU_ALWAYS&&!reference);}
void C3D_DepthTest(bool enabled,int comparison,int write){assert(enabled&&comparison==GPU_GEQUAL&&write==GPU_WRITE_COLOR);}
void C3D_AlphaBlend(int a,int b,int c,int d,int e,int f)
{assert(a==GPU_BLEND_ADD&&b==GPU_BLEND_ADD&&c==GPU_SRC_ALPHA&&d==GPU_ONE_MINUS_SRC_ALPHA&&e==GPU_ONE&&f==GPU_ZERO);}
void C3D_TexBind(int unit,C3D_Tex *t){assert(unit==0&&t->data&&t->width==8&&t->height==8);}
C3D_TexEnv *C3D_GetTexEnv(int stage){assert(stage==0);dirty=true;return &cpu_env;}
void C3D_TexEnvSrc(C3D_TexEnv *p,int mode,int a,int b,int c)
{assert(p==&cpu_env&&mode==C3D_Alpha&&a==GPU_TEXTURE0&&(b==GPU_CONSTANT||b==GPU_PRIMARY_COLOR)&&!c);p->source0=a;p->source1=b;}
void C3D_TexEnvFunc(C3D_TexEnv *p,int mode,int operation){assert(p==&cpu_env&&mode==C3D_Alpha&&operation==GPU_MODULATE);p->operation=operation;}
void C3D_TexEnvColor(C3D_TexEnv *p,uint32_t color){assert(p==&cpu_env);p->color=color;}
void C3D_DrawElements(int mode,int count,int type,const void *indices)
{
    if(dirty){gpu_env=cpu_env;dirty=false;}
    assert(mode==GPU_TRIANGLES&&count==9&&type==C3D_UNSIGNED_SHORT&&indices&&buffer&&gpu_env.source1==GPU_CONSTANT);
    const uint16_t expected[9]={0,1,2,2,1,3,4,5,6};assert(!memcmp(indices,expected,sizeof(expected)));
    submitted_indices=(unsigned)count;draws++;
}
int main(void)
{
    char name[]="/tmp/nfsmw-projected-shadow-test-XXXXXX";int fd=mkstemp(name);assert(fd>=0&&!close(fd));
    MwProjectedShadowRender r={0};side=32;
    assert(!mw_projected_shadow_render_open(&r,name)&&!allocated&&!textures);side=8;fail_linear=true;
    assert(!mw_projected_shadow_render_open(&r,name)&&!allocated&&!textures);fail_linear=false;fail_buffer=true;
    assert(!mw_projected_shadow_render_open(&r,name)&&!allocated&&!textures);fail_buffer=false;
    assert(mw_projected_shadow_render_open(&r,name)&&allocated==2&&textures==1);
    assert(!mw_projected_shadow_render_open(&r,name)&&allocated==2&&textures==1);
    MwOriginalProjectedShadowGeometry g={.rgba=0x15808080,.vertex_count=7,.strip_count=2,.strips={{0,4},{4,3}}};
    for(unsigned i=0;i<7;i++){
        g.vertices[i]=(MwOriginalProjectedShadowVertex){{100+(float)i,200+2*(float)i,20+3*(float)i},{(float)i/7,(float)i/8}};
    }
    shaderProgram_s program={0};C3D_AttrInfo attrs={0};C3D_Mtx m={{0}};
    for(unsigned i=0;i<16;i++)m.m[i]=(float)(i+1);
    MwAmbientShadowRenderConfig config={.program=&program,.attributes=&attrs,.projection_location=1,.model_location=2,
        .lighting_location=3,.projection=&m,.view=&m,.viewer_origin={100,20,-200},.world_scale=.5f,.car_position_source={1,0,0}};
    assert(mw_projected_shadow_render_draw(&r,&g,&config)&&draws==1&&flushes==2&&submitted_indices==9);
    assert(dirty&&cpu_env.source1==GPU_PRIMARY_COLOR&&gpu_env.color==0x54808080);
    for(unsigned i=0;i<16;i++)assert(uploaded.m[i]==m.m[i]*(i<12?.75f:1));
    for(unsigned i=0;i<7;i++){
        const NfsVertex *v=r.vertices+i;
        assert(v->position[0]==(float)i*.5f&&v->position[1]==(float)i*1.5f&&v->position[2]==-(float)i);
        assert(v->uv[0]==g.vertices[i].uv[0]&&v->uv[1]==1-g.vertices[i].uv[1]);
        assert(v->color[3]==84.f/255);
    }
    NfsVertex saved[7];memcpy(saved,r.vertices,sizeof(saved));unsigned old_draws=draws,old_flushes=flushes;
    g.strips[1].count=2;assert(!mw_projected_shadow_render_draw(&r,&g,&config));g.strips[1].count=3;
    g.vertices[6].uv[0]=NAN;assert(!mw_projected_shadow_render_draw(&r,&g,&config));g.vertices[6].uv[0]=6.f/7;
    g.vertex_count=MW_PROJECTED_SHADOW_MAX_VERTICES+1;assert(!mw_projected_shadow_render_draw(&r,&g,&config));g.vertex_count=7;
    assert(!memcmp(saved,r.vertices,sizeof(saved))&&draws==old_draws&&flushes==old_flushes);
    g.strip_count=0;assert(mw_projected_shadow_render_draw(&r,&g,&config)&&draws==old_draws&&flushes==old_flushes);
    mw_projected_shadow_render_close(&r);assert(!allocated&&!textures&&!r.ready);mw_projected_shadow_render_close(&r);assert(!unlink(name));
    puts("projected shadow GPU adapter: ordered strips, opacity, depth bias, invalid geometry and lifetime PASS");return 0;
}
