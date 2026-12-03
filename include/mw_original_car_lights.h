#ifndef MW_ORIGINAL_CAR_LIGHTS_H
#define MW_ORIGINAL_CAR_LIGHTS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {const unsigned char *data;size_t bytes;uint32_t count;} MwOriginalCarLightRigs;
typedef struct {uint32_t mode;float theta,phi,rgb[3],scale;} MwOriginalShaperLight;
typedef struct {
    uint32_t source_address;const char *name;MwOriginalShaperLight lights[4];
    float position[4];uint32_t override_slots;
} MwOriginalCarLightRig;
bool mw_original_car_lights_open(MwOriginalCarLightRigs *,const void *,size_t);
bool mw_original_car_lights_get(const MwOriginalCarLightRigs *,uint32_t index,MwOriginalCarLightRig *);
bool mw_original_car_lights_find(const MwOriginalCarLightRigs *,const char *name,MwOriginalCarLightRig *);
/* Exact elSetupLights800F9D10..64 +800F9DD4..9E04 color arithmetic.
 * Output is three source context color rows, not GPU ambient or final material
 * lighting. Directions, active selection, overrides and TEV consumers separate. */
bool mw_original_car_light_colours(const MwOriginalCarLightRig *,float rows[12]);
#endif
