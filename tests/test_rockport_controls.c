#include "rockport_controls.h"
#include <assert.h>
#include <math.h>

int main(void)
{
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
