#include "mw_opaque_car_material_render.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int fail;
static unsigned shaders,programs,textures,targets,draws,frames,flushes;
static unsigned viewport[4],buffer_mask_rgb,buffer_mask_alpha;
static C3D_RenderTarget *current,*scene,*transport;
static C3D_Tex *bound[3];static C3D_BufInfo *buffers;
static C3D_Tex *neutral_texture;
static C3D_TexEnv env[6],gpu[6];static bool dirty[6];
static int depth_mode,depth_write,blend_rgb_src,blend_rgb_dst,blend_alpha_src,blend_alpha_dst;
static bool colour1;
static struct {unsigned first,count;int pass;} submitted[12];
DVLB_s *DVLB_ParseFile(u32 *p,size_t n)
{assert(p&&n==4);if(fail==1)return NULL;DVLB_s *s=calloc(1,sizeof(*s));assert(s);s->numDVLE=1;shaders++;return s;}
void DVLB_Free(DVLB_s *p){assert(p&&shaders);shaders--;free(p);}
int shaderProgramInit(shaderProgram_s *p){assert(p);if(fail==2)return -1;p->vertexShader=p;programs++;return 0;}
int shaderProgramSetVsh(shaderProgram_s *p,const int *d){assert(p&&d);return fail==3?-1:0;}
void shaderProgramFree(shaderProgram_s *p){assert(p->vertexShader&&programs);programs--;p->vertexShader=NULL;}
int shaderInstanceGetUniformLocation(void *p,const char *name)
{assert(p&&name);if(fail==4)return -1;return !strcmp(name,"projection")?0:!strcmp(name,"modelView")?1:!strcmp(name,"normalView")?2:!strcmp(name,"selector")?3:!strcmp(name,"environmentUv")?4:-1;}
bool C3D_TexInitWithParams(C3D_Tex *t,void *unused,C3D_TexInitParams p)
{assert(!unused&&p.width==256&&p.height==512&&p.format==GPU_RGBA8&&p.type==GPU_TEX_PROJECTION&&p.onVram);if(fail==5)return false;t->data=malloc(256*512*4);assert(t->data);t->width=p.width;t->height=p.height;t->type=(unsigned)p.type;textures++;return true;}
void C3D_TexDelete(C3D_Tex *t){assert(t->data&&textures);textures--;free(t->data);t->data=NULL;}
void C3D_TexSetFilter(C3D_Tex *t,int a,int b){assert(t->data&&a==GPU_NEAREST&&b==GPU_NEAREST);}
void C3D_TexSetWrap(C3D_Tex *t,int a,int b){assert(t->data&&a==GPU_CLAMP_TO_EDGE&&b==GPU_CLAMP_TO_EDGE);}
C3D_RenderTarget *C3D_RenderTargetCreateFromTex(C3D_Tex *t,int face,int level,int depth)
{assert(t->data&&face==GPU_TEXFACE_2D&&!level&&depth==GPU_RB_DEPTH24_STENCIL8);if(fail==6)return NULL;C3D_RenderTarget *r=calloc(1,sizeof(*r));assert(r);r->frameBuf.width=256;r->frameBuf.height=512;r->frameBuf.colorFmt=GPU_RB_RGBA8;r->frameBuf.colorBuf=t->data;r->frameBuf.depthBuf=malloc(4);assert(r->frameBuf.depthBuf);targets++;return r;}
void C3D_RenderTargetDelete(C3D_RenderTarget *r){assert(r&&targets);targets--;free(r->frameBuf.depthBuf);free(r);}
void AttrInfo_Init(C3D_AttrInfo *a){a->count=0;}
int AttrInfo_AddLoader(C3D_AttrInfo *a,int id,int format,int count)
{assert(id==(int)a->count&&format==GPU_FLOAT&&count==(id<2?3:id==2?2:4));if(fail==7)return -1;return (int)a->count++;}
void BufInfo_Init(C3D_BufInfo *b){memset(b,0,sizeof(*b));}
int BufInfo_Add(C3D_BufInfo *b,const void *data,ptrdiff_t stride,int count,uint64_t permutation)
{assert(data&&stride==64&&count==5&&permutation==0x43210);if(fail==8)return -1;*b=(C3D_BufInfo){data,stride,count,permutation};return 0;}
void C3D_LightEnvBind(void *p){assert(!p);}
void C3D_TexEnvBufUpdate(int mode,unsigned mask)
{if(mode&C3D_RGB)buffer_mask_rgb=mask;if(mode&C3D_Alpha)buffer_mask_alpha=mask;}
C3D_TexEnv *C3D_GetTexEnv(unsigned stage){assert(stage<6);dirty[stage]=true;return env+stage;}
void C3D_TexEnvInit(C3D_TexEnv *e)
{memset(e,0,sizeof(*e));e->rgb[0]=e->alpha[0]=GPU_PREVIOUS;e->rgb_func=e->alpha_func=GPU_REPLACE;}
void C3D_TexEnvSrc(C3D_TexEnv *e,int mode,int a,int b,int c)
{int source[3]={a,b,c};if(mode&C3D_RGB)memcpy(e->rgb,source,sizeof(source));if(mode&C3D_Alpha)memcpy(e->alpha,source,sizeof(source));}
void C3D_TexEnvFunc(C3D_TexEnv *e,int mode,int op){if(mode&C3D_RGB)e->rgb_func=op;if(mode&C3D_Alpha)e->alpha_func=op;}
void C3D_TexEnvScale(C3D_TexEnv *e,int mode,int scale){if(mode&C3D_RGB)e->rgb_scale=scale;if(mode&C3D_Alpha)e->alpha_scale=scale;}
void C3D_TexEnvColor(C3D_TexEnv *e,uint32_t color){e->color=color;}
void C3D_TexEnvOpRgb(C3D_TexEnv *e,int a,int b,int c){e->rgb_op[0]=a;e->rgb_op[1]=b;e->rgb_op[2]=c;}
void C3D_AlphaTest(bool enabled,int mode,uint8_t ref){assert(!enabled&&mode==GPU_ALWAYS&&!ref);}
void C3D_CullFace(int mode){assert(mode==GPU_CULL_NONE);}
void C3D_AlphaBlend(int a,int b,int c,int d,int e,int f)
{assert(a==GPU_BLEND_ADD&&b==GPU_BLEND_ADD);blend_rgb_src=c;blend_rgb_dst=d;blend_alpha_src=e;blend_alpha_dst=f;}
void C3D_DepthTest(bool enabled,int comparison,int write){assert(enabled);depth_mode=comparison;depth_write=write;}
void C3D_TexBind(int unit,C3D_Tex *t){assert(unit>=0&&unit<3);if(unit>0)assert(t&&t->data&&C3D_TexGetType(t)==GPU_TEX_2D);bound[unit]=t;}
bool C3D_FrameDrawOn(C3D_RenderTarget *r)
{frames++;if(fail==9)return false;if(fail==10&&r==transport)return false;current=r;return true;}
void C3D_SetViewport(unsigned x,unsigned y,unsigned w,unsigned h){viewport[0]=x;viewport[1]=y;viewport[2]=w;viewport[3]=h;assert(!x&&!y&&w==240&&h==400);}
void C3D_RenderTargetClear(C3D_RenderTarget *r,int flags,uint32_t color,uint32_t depth)
{assert(r==transport&&flags==C3D_CLEAR_ALL&&!color&&!depth);}
void C3D_BindProgram(shaderProgram_s *p){assert(p->vertexShader);}
void C3D_SetAttrInfo(C3D_AttrInfo *p){assert(p->count==5);}
void C3D_SetBufInfo(C3D_BufInfo *p){assert(p->data);buffers=p;}
void C3D_FVUnifMtx4x4(int type,int id,const C3D_Mtx *m){assert(type==GPU_VERTEX_SHADER&&id>=0&&id<3&&m);}
void C3D_FVUnifSet(int type,int id,float x,float y,float z,float w)
{assert(type==GPU_VERTEX_SHADER&&!w);if(id==3){assert((x==0||x==1)&&!y&&!z);colour1=x==1;}else assert(id==4&&x==.5f&&(y==.5f||y==-.5f)&&z==.5f);}
void GSPGPU_FlushDataCache(void *p,uint32_t bytes){assert(p==buffers->data&&bytes==6*64);flushes++;}
static void upload(void){for(unsigned i=0;i<6;i++)if(dirty[i]){gpu[i]=env[i];dirty[i]=false;}}
void C3D_DrawArrays(int mode,int first,int count)
{
    assert(mode==GPU_TRIANGLES&&(first==0||first==3)&&count==3&&draws<12);upload();int pass;
    if(current==transport){
        pass=0;assert(colour1&&!bound[0]&&bound[1]==neutral_texture&&bound[2]==neutral_texture);
        assert(gpu[0].rgb[0]==GPU_PRIMARY_COLOR&&gpu[0].rgb_func==GPU_REPLACE&&depth_mode==GPU_GEQUAL&&depth_write==GPU_WRITE_ALL);
    }else{
        assert(current==scene&&!colour1&&bound[0]&&bound[0]->type==GPU_TEX_PROJECTION&&bound[1]&&bound[2]);
        if(blend_rgb_dst==GPU_ZERO){
            pass=1;assert(gpu[0].rgb[0]==GPU_TEXTURE1&&gpu[0].rgb[1]==GPU_PRIMARY_COLOR&&gpu[0].rgb_scale==GPU_TEVSCALE_2&&gpu[0].alpha_scale==GPU_TEVSCALE_2);
            assert(depth_mode==GPU_GEQUAL&&depth_write==GPU_WRITE_ALL&&blend_rgb_src==GPU_ONE&&blend_alpha_src==GPU_ONE&&blend_alpha_dst==GPU_ZERO);
        }else{
            pass=2;assert(depth_mode==GPU_EQUAL&&depth_write==GPU_WRITE_COLOR&&blend_rgb_src==GPU_ONE&&blend_rgb_dst==GPU_ONE&&blend_alpha_src==GPU_ZERO&&blend_alpha_dst==GPU_ONE);
            assert(buffer_mask_alpha==1&&!buffer_mask_rgb&&gpu[0].rgb[0]==GPU_TEXTURE0&&gpu[0].rgb_op[0]==GPU_TEVOP_RGB_SRC_ALPHA);
            assert(gpu[1].rgb_op[0]==GPU_TEVOP_RGB_ONE_MINUS_SRC_ALPHA&&gpu[2].rgb[1]==GPU_TEXTURE2&&gpu[3].rgb[1]==GPU_PREVIOUS_BUFFER);
            assert(gpu[4].rgb[0]==GPU_TEXTURE0&&gpu[4].rgb[1]==GPU_PREVIOUS_BUFFER&&gpu[4].rgb_scale==GPU_TEVSCALE_4);
            assert(gpu[0].color==(first?0:0x44332211u)&&gpu[1].color==(first?0:0x88776655u));
        }
    }
    submitted[draws].first=(unsigned)first;submitted[draws].count=(unsigned)count;submitted[draws].pass=pass;draws++;
}
static C3D_Mtx identity(void){C3D_Mtx m={0};for(unsigned i=0;i<4;i++)m.r[i].c[3-i]=1;return m;}
static void reset_counts(void){draws=frames=flushes=0;memset(submitted,0,sizeof(submitted));}
int main(void)
{
    unsigned char neutral_data[8*8*4]={0};C3D_Tex neutral={.data=neutral_data,.width=8,.height=8,.type=GPU_TEX_2D};neutral_texture=&neutral;
    MwOpaqueCarMaterialRender invalid={0};assert(!mw_opaque_car_material_render_open(&invalid,NULL)&&!shaders);
    neutral.type=GPU_TEX_PROJECTION;assert(!mw_opaque_car_material_render_open(&invalid,&neutral)&&!shaders);neutral.type=GPU_TEX_2D;
    for(fail=1;fail<=7;fail++){
        MwOpaqueCarMaterialRender failed={0};assert(!mw_opaque_car_material_render_open(&failed,&neutral));
        assert(!failed.ready&&!shaders&&!programs&&!textures&&!targets);
    }
    fail=0;MwOpaqueCarMaterialRender renderer={0};assert(mw_opaque_car_material_render_open(&renderer,&neutral));
    assert(shaders==1&&programs==1&&textures==1&&targets==1&&!mw_opaque_car_material_render_open(&renderer,&neutral));transport=renderer.transport;
    unsigned char base_data[4]={1,2,3,4},env_data[4]={5,6,7,8},output_data[4]={0},depth_data[4]={0};
    C3D_Tex base={.data=base_data,.width=8,.height=8},environment={.data=env_data,.width=128,.height=128};
    C3D_RenderTarget output={.frameBuf={.width=240,.height=400,.colorBuf=output_data,.depthBuf=depth_data,.colorFmt=GPU_RB_RGBA8}};scene=&output;
    MwOpaqueCarMaterialVertex vertices[6]={0};for(unsigned i=0;i<6;i++){vertices[i].source_normal[2]=1;for(unsigned c=0;c<4;c++){vertices[i].colour0[c]=.5f;vertices[i].colour1[c]=.25f;}}
    MwOpaqueCarMaterialBatch batches[2]={0};
    for(unsigned i=0;i<2;i++)batches[i]=(MwOpaqueCarMaterialBatch){.first=i*3,.count=3,.base=&base,.environment=&environment,
        .model_view=identity(),.normal_view=identity(),.k0_rgba=0x11223344,.k1_rgba=0x55667788,.material_enabled=i==0};
    C3D_Mtx projection=identity();MwOpaqueCarMaterialDraw draw={vertices,6,batches,2,&projection,&output};
    assert(mw_opaque_car_material_render_validate(&draw));
    batches[1].source_blend_mode=1;assert(!mw_opaque_car_material_render_draw(&renderer,&draw)&&!draws&&!frames);batches[1].source_blend_mode=0;
    batches[1].source_alpha_test_mode=1;assert(!mw_opaque_car_material_render_draw(&renderer,&draw)&&!frames);batches[1].source_alpha_test_mode=2;
    batches[1].first=UINT32_MAX;assert(!mw_opaque_car_material_render_draw(&renderer,&draw)&&!frames);batches[1].first=3;
    vertices[5].colour1[3]=NAN;assert(!mw_opaque_car_material_render_draw(&renderer,&draw)&&!frames);vertices[5].colour1[3]=.25f;
    vertices[5].source_normal[2]=0;assert(!mw_opaque_car_material_render_draw(&renderer,&draw)&&!frames);vertices[5].source_normal[2]=1;
    batches[1].normal_view=(C3D_Mtx){0};assert(!mw_opaque_car_material_render_draw(&renderer,&draw)&&!frames);batches[1].normal_view=identity();
    void *old_data=base.data;base.data=renderer.colour1.data;assert(!mw_opaque_car_material_render_draw(&renderer,&draw)&&!frames);base.data=old_data;
    fail=8;assert(!mw_opaque_car_material_render_draw(&renderer,&draw)&&!frames&&!draws);fail=9;assert(!mw_opaque_car_material_render_draw(&renderer,&draw)&&!draws);fail=10;assert(!mw_opaque_car_material_render_draw(&renderer,&draw)&&!draws&&current==scene);fail=0;reset_counts();
    assert(mw_opaque_car_material_render_draw(&renderer,&draw)&&draws==6&&frames==3&&flushes==1&&current==scene&&viewport[2]==240&&viewport[3]==400);
    const unsigned order[6]={0,3,0,0,3,3};const int pass[6]={0,0,1,2,1,2};for(unsigned i=0;i<6;i++)assert(submitted[i].first==order[i]&&submitted[i].pass==pass[i]);
    assert(dirty[0]&&!buffer_mask_rgb&&!buffer_mask_alpha&&!bound[0]&&bound[1]==&neutral&&bound[2]==&neutral);upload();assert(gpu[0].rgb[0]==GPU_TEXTURE0&&gpu[0].rgb[1]==GPU_PRIMARY_COLOR&&gpu[0].rgb_func==GPU_MODULATE);
    assert(depth_mode==GPU_GEQUAL&&depth_write==GPU_WRITE_ALL&&blend_rgb_dst==GPU_ZERO);
    mw_opaque_car_material_render_close(&renderer);assert(!renderer.ready&&!shaders&&!programs&&!textures&&!targets&&bound[1]==&neutral&&bound[2]==&neutral&&!bound[0]);mw_opaque_car_material_render_close(&renderer);
    puts("opaque car adapter: source policy, ordered passes, geometry guards, GPU state and resource ownership PASS");return 0;
}
