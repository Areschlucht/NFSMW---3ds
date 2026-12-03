#ifndef MW_CAR_HARMONIC_MATERIALS_H
#define MW_CAR_HARMONIC_MATERIALS_H
#include "mw_original_car_harmonic.h"
typedef struct {const unsigned char *data;size_t bytes;uint32_t count;} MwCarHarmonicMaterials;
typedef struct {
    const char *name;MwCarHarmonicMaterial material;
    uint32_t state[4]; /* Original cache+48/+4C packedK0/K1, then+50/+54. */
} MwCarHarmonicMaterialRow;
bool mw_car_harmonic_materials_open(MwCarHarmonicMaterials *,const void *,size_t);
bool mw_car_harmonic_materials_get(const MwCarHarmonicMaterials *,uint32_t index,MwCarHarmonicMaterialRow *);
bool mw_car_harmonic_materials_find(const MwCarHarmonicMaterials *,uint32_t actual_material_key,MwCarHarmonicMaterialRow *);
#endif
