/* Independent checks against STITCH_COL.h IDs and USA audioimpact volumes. */
#include "mw_impact_levels.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

int main(void)
{
    const unsigned volumes[] = {20000, 20000, 23000, 26000};
    float gain = 0;
    for (unsigned car = 0; car < 2; ++car) {
        for (unsigned side = 0; side < 2; ++side) {
            unsigned base = (car ? 0 : 41) + 16 * side;
            for (int step = -1; step <= 601; ++step) {
                unsigned level = step < 100 ? 0 : step < 300 ? 1 : step < 500 ? 2 : 3;
                for (unsigned n = 1; n <= 8; ++n) {
                    unsigned id = mw_impact_select(car, side, step / 600.f, n, &gain);
                    assert(id == base + 4 * level + n % 4);
                    assert(gain == volumes[level] / 32768.f);
                }
            }
        }
    }
    assert(mw_impact_select(true, false, 1, UINT_MAX, &gain) == 15);
    assert(mw_impact_select(false, true, NAN, 0, &gain) == 608 && gain == 0);
    assert(mw_impact_select(false, true, INFINITY, 0, &gain) == 608 && gain == 0);
    assert(mw_impact_select(false, true, 0, 0, NULL) == 608);
    puts("Impact levels: all 64 car/wall IDs, gain, thresholds and invalid inputs passed");
}
