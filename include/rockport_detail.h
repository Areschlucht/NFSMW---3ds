#ifndef ROCKPORT_DETAIL_H
#define ROCKPORT_DETAIL_H
/* Measure the distance to the horizontal footprint, in GameCube world axes.
   A road span can cross the camera even when its model pivot is far away.
   Retain the old pivot distance when that is closer. */
static inline float rockport_detail_scale(const float camera[3],const float pivot[3],
                                          const float bounds[6])
{
    float distance2=0,footprint2=0;
    for(unsigned i=0;i<2;i++){
        float x=camera[i],delta=x-pivot[i];
        float gap=x<bounds[i]?bounds[i]-x:x>bounds[i+3]?x-bounds[i+3]:0;
        distance2+=delta*delta;
        footprint2+=gap*gap;
    }
    if(footprint2<distance2)distance2=footprint2;
    if(distance2<=1225.f)return 1.f;
    return distance2>=5625.f?.5f:1.f-(distance2-1225.f)/8800.f;
}
#endif
