#ifndef ROCKPORT_CONTROLS_H
#define ROCKPORT_CONTROLS_H
#include <stdbool.h>

typedef struct {
    bool throttle, brake, reverse, handbrake, nitrous, look_back;
} RockportPedals;

/* GameCube drive_analog uses R/L and A/B. 3DS shoulders are digital.
   Select/ZL and Y substitute for C-stick down with automatic shifting. */
static inline RockportPedals rockport_controls(bool classic, bool a, bool b,
    bool y, bool l, bool r, bool rear)
{
    if (classic)
        return (RockportPedals){a, b, y, r, l, rear};
    return (RockportPedals){r, l, false, a, b, rear || y};
}
/* drive_analog ALX_L and ALX_R both specify LowerDZ=0.3. Remap the
   remaining Circle Pad travel linearly to preserve full steering lock. */
static inline float rockport_steering(bool classic, float axis)
{
    if (classic) return axis;
    if (axis > .3f) return (axis - .3f) / .7f;
    if (axis < -.3f) return (axis + .3f) / .7f;
    return 0;
}
#endif
