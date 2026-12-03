#ifndef MW_ORIGINAL_CAR_LIGHT_DIRECTIONS_H
#define MW_ORIGINAL_CAR_LIGHT_DIRECTIONS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Initial source CarsInGame mode2 results for an authored SunInfo profile.
 * Source render axes, before local/view transforms. Not a GPU light model. */
typedef struct {const unsigned char *data;size_t bytes;uint32_t count;} MwOriginalCarLightDirections;
typedef struct {
    uint32_t sun_key;const char *name;float sun_direction[3];
    float direction[3][3],colour[3][4];
} MwOriginalCarLightDirectionProfile;
bool mw_original_car_light_directions_open(MwOriginalCarLightDirections *,const void *,size_t);
bool mw_original_car_light_directions_get(const MwOriginalCarLightDirections *,uint32_t index,MwOriginalCarLightDirectionProfile *);
bool mw_original_car_light_directions_find(const MwOriginalCarLightDirections *,uint32_t sun_key,MwOriginalCarLightDirectionProfile *);
#endif
