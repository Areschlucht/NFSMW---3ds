#ifndef MW_OPAQUE_MOCK_C3D_H
#define MW_OPAQUE_MOCK_C3D_H
#include <3ds.h>
typedef union {float m[16];struct {float c[4];} r[4];} C3D_Mtx;
typedef struct {void *data;uint16_t width,height;unsigned type;} C3D_Tex;
enum {GPU_TEX_2D=0};
static inline unsigned C3D_TexGetType(C3D_Tex *t){return t->type;}
typedef struct {uint16_t width,height;int format,type;bool onVram;} C3D_TexInitParams;
typedef struct {unsigned count;} C3D_AttrInfo;
typedef struct {const void *data;ptrdiff_t stride;int count;uint64_t permutation;} C3D_BufInfo;
typedef struct {void *vertexShader;} shaderProgram_s;
typedef struct {unsigned numDVLE;int DVLE[1];} DVLB_s;
typedef struct {struct {unsigned width,height;void *colorBuf,*depthBuf;int colorFmt;} frameBuf;} C3D_RenderTarget;
typedef struct {int rgb[3],alpha[3],rgb_op[3],alpha_op[3],rgb_func,alpha_func,rgb_scale,alpha_scale;uint32_t color;} C3D_TexEnv;
enum {C3D_RGB=1,C3D_Alpha=2,C3D_Both=3};
enum {GPU_RB_RGBA8,GPU_RGBA8,GPU_TEX_PROJECTION,GPU_TEXFACE_2D,GPU_RB_DEPTH24_STENCIL8,GPU_FLOAT,
    GPU_NEAREST,GPU_CLAMP_TO_EDGE,GPU_ALWAYS,GPU_CULL_NONE,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,
    GPU_TEXTURE0,GPU_TEXTURE1,GPU_TEXTURE2,GPU_PRIMARY_COLOR,GPU_CONSTANT,GPU_PREVIOUS,GPU_PREVIOUS_BUFFER,
    GPU_MODULATE,GPU_REPLACE,GPU_MULTIPLY_ADD,GPU_TEVSCALE_2,GPU_TEVSCALE_4,GPU_GEQUAL,GPU_EQUAL,
    GPU_WRITE_ALL,GPU_WRITE_COLOR,GPU_TEVOP_RGB_SRC_ALPHA,GPU_TEVOP_RGB_SRC_COLOR,
    GPU_TEVOP_RGB_ONE_MINUS_SRC_ALPHA,GPU_TRIANGLES,GPU_VERTEX_SHADER,C3D_CLEAR_ALL};
DVLB_s *DVLB_ParseFile(u32 *,size_t);void DVLB_Free(DVLB_s *);
int shaderProgramInit(shaderProgram_s *);int shaderProgramSetVsh(shaderProgram_s *,const int *);void shaderProgramFree(shaderProgram_s *);
int shaderInstanceGetUniformLocation(void *,const char *);
bool C3D_TexInitWithParams(C3D_Tex *,void *,C3D_TexInitParams);void C3D_TexDelete(C3D_Tex *);
void C3D_TexSetFilter(C3D_Tex *,int,int);void C3D_TexSetWrap(C3D_Tex *,int,int);
C3D_RenderTarget *C3D_RenderTargetCreateFromTex(C3D_Tex *,int,int,int);void C3D_RenderTargetDelete(C3D_RenderTarget *);
void AttrInfo_Init(C3D_AttrInfo *);int AttrInfo_AddLoader(C3D_AttrInfo *,int,int,int);
void BufInfo_Init(C3D_BufInfo *);int BufInfo_Add(C3D_BufInfo *,const void *,ptrdiff_t,int,uint64_t);
void C3D_LightEnvBind(void *);void C3D_TexEnvBufUpdate(int,unsigned);C3D_TexEnv *C3D_GetTexEnv(unsigned);
void C3D_TexEnvInit(C3D_TexEnv *);void C3D_TexEnvSrc(C3D_TexEnv *,int,int,int,int);void C3D_TexEnvFunc(C3D_TexEnv *,int,int);
void C3D_TexEnvScale(C3D_TexEnv *,int,int);void C3D_TexEnvColor(C3D_TexEnv *,uint32_t);void C3D_TexEnvOpRgb(C3D_TexEnv *,int,int,int);
void C3D_AlphaTest(bool,int,uint8_t);void C3D_CullFace(int);void C3D_AlphaBlend(int,int,int,int,int,int);
void C3D_DepthTest(bool,int,int);void C3D_TexBind(int,C3D_Tex *);
bool C3D_FrameDrawOn(C3D_RenderTarget *);void C3D_SetViewport(unsigned,unsigned,unsigned,unsigned);
void C3D_RenderTargetClear(C3D_RenderTarget *,int,uint32_t,uint32_t);void C3D_BindProgram(shaderProgram_s *);
void C3D_SetAttrInfo(C3D_AttrInfo *);void C3D_SetBufInfo(C3D_BufInfo *);
void C3D_FVUnifMtx4x4(int,int,const C3D_Mtx *);void C3D_FVUnifSet(int,int,float,float,float,float);
void C3D_DrawArrays(int,int,int);
#endif
