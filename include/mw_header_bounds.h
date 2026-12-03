#ifndef MW_HEADER_BOUNDS_H
#define MW_HEADER_BOUNDS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Exact original stored header bounds for the explicit currently-rendered
 * part selection. This is not proof of the complete original RideInfo/LOD
 * selector. BMW provisional tire mapping is retained as a distinct flag. */
enum {MW_HEADER_BOUNDS_SCENE_SELECTION=1,MW_HEADER_BOUNDS_PROVISIONAL_TIRE=2};
typedef struct {
    const unsigned char *data;size_t bytes;
    uint32_t count,scene_crc,flags,source_car_type,car_info_crc;
    float minimum_source[3],maximum_source[3];
} MwHeaderBounds;
/* Borrowed packet, validated against the actual admitted NFM payload CRC.
 * Recomputes source bInitBoundingBox/bExpandBoundingBox union from all records;
 * rejects mismatched CRC/selection/extent without changing previous output. */
bool mw_header_bounds_open(MwHeaderBounds *,const void *,size_t,uint32_t scene_crc);
#endif
