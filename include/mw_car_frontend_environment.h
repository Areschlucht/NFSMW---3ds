#ifndef MW_CAR_FRONTEND_ENVIRONMENT_H
#define MW_CAR_FRONTEND_ENVIRONMENT_H
#include <stdbool.h>
#include <stdint.h>
/* Source FEManager eGarageType, not the native menu-page/platform index. */
typedef struct {
    uint32_t garage_type,texture_key;
    const char *prefix,*texture_name,*texture_path,*garage_path;
} MwCarFrontendEnvironment;
/* Actual source garage prefix/name selector plus CARSELECTENVMAP suffix.
 * Types3/4 share CSHOP. Unsupported types reject without changing output;
 * this function does not invent a static fallback for ingame SphereMap. */
bool mw_car_frontend_environment(uint32_t garage_type,MwCarFrontendEnvironment *out);
#endif
