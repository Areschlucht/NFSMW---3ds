#ifndef MW_SHADOW_MOCK_CITRO3D_H
#define MW_SHADOW_MOCK_CITRO3D_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef union {float m[16];struct {float c[4];} r[4];} C3D_Mtx;
typedef struct {void *data;uint16_t width,height;} C3D_Tex;
typedef struct {void *pointer;ptrdiff_t stride;int attributes;uint64_t permutation;} C3D_BufInfo;
typedef struct {int unused;} C3D_AttrInfo;
typedef struct {int unused;} shaderProgram_s;
typedef struct {int source0,source1,operation;uint32_t color;} C3D_TexEnv;
enum {GPU_LINEAR,GPU_NEAREST,GPU_CLAMP_TO_EDGE,GPU_VERTEX_SHADER,GPU_CULL_NONE,GPU_ALWAYS,GPU_GREATER,
    GPU_WRITE_COLOR,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ZERO,
    C3D_Alpha,GPU_TEXTURE0,GPU_CONSTANT,GPU_MODULATE,GPU_TRIANGLE_STRIP,GPU_PRIMARY_COLOR,GPU_GEQUAL,GPU_TRIANGLES,C3D_UNSIGNED_SHORT};
void *linearMemAlign(size_t,size_t);void linearFree(void *);
void BufInfo_Init(C3D_BufInfo *);int BufInfo_Add(C3D_BufInfo *,const void *,ptrdiff_t,int,uint64_t);
void C3D_TexDelete(C3D_Tex *);void C3D_TexSetFilter(C3D_Tex *,int,int);void C3D_TexSetWrap(C3D_Tex *,int,int);
void GSPGPU_FlushDataCache(void *,uint32_t);void C3D_BindProgram(shaderProgram_s *);void C3D_SetAttrInfo(C3D_AttrInfo *);
void C3D_SetBufInfo(C3D_BufInfo *);void C3D_FVUnifMtx4x4(int,int,const C3D_Mtx *);
void C3D_FVUnifSet(int,int,float,float,float,float);void C3D_CullFace(int);void C3D_AlphaTest(bool,int,uint8_t);
void C3D_DepthTest(bool,int,int);void C3D_AlphaBlend(int,int,int,int,int,int);void C3D_TexBind(int,C3D_Tex *);
C3D_TexEnv *C3D_GetTexEnv(int);void C3D_TexEnvSrc(C3D_TexEnv *,int,int,int,int);
void C3D_TexEnvFunc(C3D_TexEnv *,int,int);void C3D_TexEnvColor(C3D_TexEnv *,uint32_t);
void C3D_DrawArrays(int,int,int);
void C3D_DrawElements(int,int,int,const void *);
#endif
