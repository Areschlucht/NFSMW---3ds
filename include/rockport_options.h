#ifndef ROCKPORT_OPTIONS_H
#define ROCKPORT_OPTIONS_H
#include <stdbool.h>
#include <stdint.h>
enum { OPT_CONTROLS, OPT_MUSIC, OPT_ENGINE, OPT_UNITS, OPT_CAMERA, OPT_BACK, OPT_EXIT, OPT_COUNT };
typedef struct {
    uint8_t music, engine, imperial, camera, classic;
    uint32_t sequence;
} RockportOptions;
void rockport_options_load(RockportOptions *, const char *root);
bool rockport_options_save(RockportOptions *, const char *root);
bool rockport_options_adjust(RockportOptions *, unsigned row, int direction);
const char *rockport_option_label(const RockportOptions *, unsigned row);
#endif
