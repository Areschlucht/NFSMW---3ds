#define _POSIX_C_SOURCE 200809L
#include "mw_ambient_shadow_render.h"
#include <tex3ds.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static unsigned allocated,texture_live,draws,flushes,uniforms;
static int widths=32,fail_buffer,fail_linear;
static C3D_BufInfo *bound;static C3D_TexEnv env,gpu_env;static bool env_dirty;
static unsigned drawn_first[3],drawn_count[3];
static C3D_Mtx drawn_model;
void *linearMemAlign(size_t bytes,size_t alignment)
{if(fail_linear)return NULL;void *p=NULL;if(posix_memalign(&p,alignment,bytes))return NULL;allocated++;return p;}
void linearFree(void *p){assert(p&&allocated);allocated--;free(p);}
void BufInfo_Init(C3D_BufInfo *p){memset(p,0,sizeof(*p));}
int BufInfo_Add(C3D_BufInfo *p,const void *data,ptrdiff_t stride,int n,uint64_t permutation)
{if(fail_buffer)return -1;*p=(C3D_BufInfo){(void *)data,stride,n,permutation};return 0;}
Tex3DS_Texture Tex3DS_TextureImportStdio(FILE *f,C3D_Tex *t,void *unused,bool vram)
{assert(f&&!unused&&!vram);t->data=malloc(4096);assert(t->data);t->width=(uint16_t)widths;t->height=32;texture_live++;return malloc(1);}
void Tex3DS_TextureFree(Tex3DS_Texture p){assert(p);free(p);}
void C3D_TexDelete(C3D_Tex *t){assert(t->data&&texture_live);free(t->data);t->data=NULL;texture_live--;}
void C3D_TexSetFilter(C3D_Tex *t,int a,int b){assert(t->data&&a==GPU_LINEAR&&b==GPU_NEAREST);}
void C3D_TexSetWrap(C3D_Tex *t,int a,int b){assert(t->data&&a==GPU_CLAMP_TO_EDGE&&b==GPU_CLAMP_TO_EDGE);}
void GSPGPU_FlushDataCache(void *p,uint32_t bytes){assert(p&&bytes==24*sizeof(NfsVertex));flushes++;}
void C3D_BindProgram(shaderProgram_s *p){assert(p);}
void C3D_SetAttrInfo(C3D_AttrInfo *p){assert(p);}
void C3D_SetBufInfo(C3D_BufInfo *p){assert(p->stride==48&&p->attributes==4&&p->permutation==0x3210);bound=p;}
void C3D_FVUnifMtx4x4(int type,int id,const C3D_Mtx *m){assert(type==GPU_VERTEX_SHADER&&id>=0&&m);uniforms++;if(id==2)drawn_model=*m;}
void C3D_FVUnifSet(int type,int id,float x,float y,float z,float w){assert(type==GPU_VERTEX_SHADER&&id>=0&&x==1&&y==0&&z==0&&w==0);uniforms++;}
void C3D_CullFace(int mode){assert(mode==GPU_CULL_NONE);}
void C3D_AlphaTest(bool enabled,int mode,uint8_t reference){assert(!enabled&&mode==GPU_ALWAYS&&!reference);}
void C3D_DepthTest(bool enabled,int comparison,int write){assert(enabled&&comparison==GPU_GEQUAL&&write==GPU_WRITE_COLOR);}
void C3D_AlphaBlend(int a,int b,int c,int d,int e,int f)
{assert(a==GPU_BLEND_ADD&&b==GPU_BLEND_ADD&&c==GPU_SRC_ALPHA&&d==GPU_ONE_MINUS_SRC_ALPHA&&e==GPU_ONE&&f==GPU_ZERO);}
void C3D_TexBind(int unit,C3D_Tex *t){assert(unit==0&&t->data&&t->width==32&&t->height==32);}
C3D_TexEnv *C3D_GetTexEnv(int stage){assert(stage==0);env_dirty=true;return &env;}
void C3D_TexEnvSrc(C3D_TexEnv *p,int mode,int a,int b,int c)
{assert(p==&env&&mode==C3D_Alpha&&a==GPU_TEXTURE0&&(b==GPU_CONSTANT||b==GPU_PRIMARY_COLOR)&&c==0);p->source0=a;p->source1=b;}
void C3D_TexEnvFunc(C3D_TexEnv *p,int mode,int operation){assert(p==&env&&mode==C3D_Alpha&&operation==GPU_MODULATE);p->operation=operation;}
void C3D_TexEnvColor(C3D_TexEnv *p,uint32_t rgba){assert(p==&env);p->color=rgba;}
static void upload_environment(void)
{if(env_dirty){gpu_env=env;env_dirty=false;}}
void C3D_DrawArrays(int mode,int first,int count)
{
    upload_environment();
    assert(mode==GPU_TRIANGLE_STRIP&&count==8&&first>=0&&first<=16&&first%8==0&&bound);
    assert(draws<3&&gpu_env.source1==GPU_CONSTANT);drawn_first[draws]=(unsigned)first;drawn_count[draws]=(unsigned)count;draws++;
}
int main(void)
{
    char name[]="/tmp/nfsmw-shadow-render-test-XXXXXX";int fd=mkstemp(name);assert(fd>=0&&!close(fd));
    MwAmbientShadowRender owner={0};widths=16;
    assert(!mw_ambient_shadow_render_open(&owner,name)&&!owner.ready&&!texture_live&&!allocated);
    widths=32;fail_linear=1;
    assert(!mw_ambient_shadow_render_open(&owner,name)&&!texture_live&&!allocated);fail_linear=0;fail_buffer=1;
    assert(!mw_ambient_shadow_render_open(&owner,name)&&!texture_live&&!allocated);fail_buffer=0;
    assert(mw_ambient_shadow_render_open(&owner,name)&&allocated==1&&texture_live==1&&owner.ready);
    assert(!mw_ambient_shadow_render_open(&owner,name)&&allocated==1&&texture_live==1);
    shaderProgram_s program={0};C3D_AttrInfo attributes={0};C3D_Mtx matrix={{0}};
    for(unsigned i=0;i<16;i++)matrix.m[i]=(float)(i+1);
    MwAmbientShadowRenderConfig config={.program=&program,.attributes=&attributes,.projection_location=1,.model_location=2,
        .lighting_location=3,.projection=&matrix,.view=&matrix,.viewer_origin={100,20,-200},.world_scale=.5f,.car_position_source={1,0,0}};
    MwOriginalAmbientShadowGeometry g={.rgba=0x15808080,.strip_mask=5};
    for(unsigned i=0;i<16;i++){
        g.positions_source[i][0]=100+(float)i;g.positions_source[i][1]=200+(float)i*2;g.positions_source[i][2]=20+(float)i*3;
        g.uv[i][0]=(float)(i%4)/3;g.uv[i][1]=(float)(i/4)/3;
    }
    assert(mw_ambient_shadow_render_draw(&owner,&g,&config)&&draws==2&&flushes==1&&uniforms==3);
    for(unsigned i=0;i<16;i++)assert(drawn_model.m[i]==matrix.m[i]*(i<12?.75f:1));
    assert(drawn_first[0]==0&&drawn_first[1]==16&&drawn_count[0]==8&&drawn_count[1]==8);
    assert(env.color==0x54808080&&env.source1==GPU_PRIMARY_COLOR);
    /* A following vehicle draw must receive the restoration. Updating the
       CPU structure alone after the shadow draw does not dirty SDK state. */
    assert(env_dirty);upload_environment();assert(gpu_env.source1==GPU_PRIMARY_COLOR);
    const unsigned indices[24]={0,4,1,5,2,6,3,7,4,8,5,9,6,10,7,11,8,12,9,13,10,14,11,15};
    for(unsigned i=0;i<24;i++){
        unsigned j=indices[i];const NfsVertex *v=owner.vertices+i;
        assert(v->position[0]==(float)j*.5f&&v->position[1]==(float)j*1.5f&&v->position[2]==-(float)j);
        assert(v->normal[0]==0&&v->normal[1]==1&&v->normal[2]==0);
        assert(v->uv[0]==g.uv[j][0]&&v->uv[1]==1-g.uv[j][1]);
        assert(v->color[0]==128.0f/255&&v->color[1]==128.0f/255&&v->color[2]==128.0f/255&&v->color[3]==84.0f/255);
    }
    NfsVertex saved[24];memcpy(saved,owner.vertices,sizeof(saved));unsigned old_draws=draws,old_flushes=flushes;
    g.positions_source[15][0]=NAN;
    assert(!mw_ambient_shadow_render_draw(&owner,&g,&config)&&!memcmp(saved,owner.vertices,sizeof(saved))&&draws==old_draws&&flushes==old_flushes);
    g.positions_source[15][0]=115;g.strip_mask=8;
    assert(!mw_ambient_shadow_render_draw(&owner,&g,&config)&&draws==old_draws);g.strip_mask=0;
    assert(mw_ambient_shadow_render_draw(&owner,&g,&config)&&draws==old_draws&&flushes==old_flushes);
    mw_ambient_shadow_render_close(&owner);assert(!owner.ready&&!allocated&&!texture_live);
    mw_ambient_shadow_render_close(&owner);assert(!unlink(name));
    puts("ambient shadow renderer: source strips, coordinates, alpha transport and lifetime PASS");return 0;
}
