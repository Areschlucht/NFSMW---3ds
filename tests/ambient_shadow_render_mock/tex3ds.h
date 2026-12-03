#ifndef MW_SHADOW_MOCK_TEX3DS_H
#define MW_SHADOW_MOCK_TEX3DS_H
#include <stdio.h>
#include "citro3d.h"
typedef void *Tex3DS_Texture;
Tex3DS_Texture Tex3DS_TextureImportStdio(FILE *,C3D_Tex *,void *,bool);
void Tex3DS_TextureFree(Tex3DS_Texture);
#endif
