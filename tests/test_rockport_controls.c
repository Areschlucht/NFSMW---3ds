#include "rockport_controls.h"
#include <assert.h>
#include <math.h>

int main(void)
{
    for (unsigned bits=0;bits<32;bits++) {
        bool entering=bits&1, resume=bits&2, racing=bits&4, grid=bits&8, reset=bits&16;
        RockportPlacement p=rockport_placement(entering,resume,racing,grid,reset);
        assert((p==ROCKPORT_RACE_GRID)==grid);
        assert((p==ROCKPORT_RECOVER_GATE)==(!grid && racing && reset));
        assert((p==ROCKPORT_ROAM_SPAWN)==(!grid && !racing && (reset || (entering && !resume))));
        if (!grid && !reset && (racing || resume || !entering)) assert(p==ROCKPORT_KEEP_POSE);
    }
    for (unsigned bits = 0; bits < 64; ++bits) {
        bool a = bits&1, b = bits&2, y = bits&4, l = bits&8, r = bits&16, rear = bits&32;
        RockportPedals gc = rockport_controls(false,a,b,y,l,r,rear);
        assert(gc.throttle == r && gc.brake == l && gc.handbrake == a && gc.nitrous == b);
        assert(!gc.reverse && gc.look_back == (y || rear));
        RockportPedals old = rockport_controls(true,a,b,y,l,r,rear);
        assert(old.throttle == a && old.reverse == y && old.brake == b);
        assert(old.handbrake == r && old.nitrous == l && old.look_back == rear);
    }
    assert(rockport_steering(false,.3f)==0 && rockport_steering(false,-.3f)==0);
    assert(rockport_steering(true,.2f)==.2f);
    assert(rockport_steering(false,1)==1 && rockport_steering(false,-1)==-1);
    assert(fabsf(rockport_steering(false,-.65f)+.5f)<.00001f);
}
