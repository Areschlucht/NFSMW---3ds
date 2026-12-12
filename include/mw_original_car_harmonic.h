#ifndef MW_ORIGINAL_CAR_HARMONIC_H
#define MW_ORIGINAL_CAR_HARMONIC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Actual source eLightMaterial cache floats0..17, not guessed PBR parameters. */
typedef struct {float cache[18];uint32_t key;} MwCarHarmonicMaterial;
typedef struct {float colour[16],direction[16],eye[4];uint32_t type;} MwCarHarmonicContext;
typedef struct {
    float alpha_min,alpha_max,light_scale,specular_scale,specular_scale_ingame;
    uint32_t enabled_mask;bool hack_alpha,in_game;
} MwCarHarmonicParameters;
typedef struct {float x,y;} MwCarHarmonicPair;
typedef struct {
    MwCarHarmonicPair pairs[32];float local[32];
    uint32_t enabled_mask;bool in_game,ready;
} MwCarHarmonicPrepared;
typedef struct {int16_t position[3];int8_t normal[3];} MwCarHarmonicVertex;
typedef struct {uint8_t colour0[4],colour1[4];} MwCarHarmonicChannels;
/* Original static defaults. Game-flow state must be supplied by the caller. */
void mw_car_harmonic_parameters(MwCarHarmonicParameters *,bool in_game);
/* Loading/object/material phase, no retained pointers. Only source dynamic
 * context type0 is admitted; actual model-local context producers stay external. */
bool mw_car_harmonic_prepare(MwCarHarmonicPrepared *,const MwCarHarmonicMaterial *,const MwCarHarmonicContext *,const MwCarHarmonicParameters *);
/* Source packed POS16/GQR5(scale11), NRM8/GQR7(scale6), output GQR6(U8scale7).
 * Output includes the source COLOR0 red-bit dirty marker. No invented lighting,
 * geometry lookup, material selection or reflected UV is generated here. */
bool mw_car_harmonic_vertex(const MwCarHarmonicPrepared *,const MwCarHarmonicVertex *,MwCarHarmonicChannels *);
#endif
