#include "rockport_detail.h"
#include <assert.h>
int main(void)
{
    const float span[]={-80,-6,9,80,6,12},pivot[]={80,0,10};
    float camera[]={-75,0,0};
    assert(rockport_detail_scale(camera,pivot,span)==1);
    camera[1]=41;
    assert(rockport_detail_scale(camera,pivot,span)==1);
    camera[1]=60;
    float mid=rockport_detail_scale(camera,pivot,span);
    assert(mid>.5f&&mid<1);
    camera[1]=81;
    assert(rockport_detail_scale(camera,pivot,span)==.5f);
    assert(rockport_detail_scale(camera,camera,span)==1);
    return 0;
}
