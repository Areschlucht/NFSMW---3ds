#ifndef MW_NIS_REV_H
#define MW_NIS_REV_H
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

/* US little-endian EngRevDataPoint data on the 3DS. Slot zero is the
   local engine in this port. Keep the scene clock separate from physics. */
typedef struct { float time; int32_t rpm, torque; } MwRevPoint;
typedef struct { uint32_t count; MwRevPoint points[]; } MwRevCurve;
_Static_assert(sizeof(MwRevPoint)==12, "Unexpected point layout");

static inline bool mw_rev_valid(const MwRevCurve *curve,size_t bytes)
{
    if(!curve||bytes<4||curve->count<2||curve->count>4096||
       bytes!=4+12*curve->count)return false;
    float last=0;
    for(unsigned i=0;i<curve->count;i++){
        MwRevPoint p=curve->points[i];
        if(!isfinite(p.time)||p.time<last||p.rpm<1||p.rpm>20000||
           p.torque<0||p.torque>100)return false;
        last=p.time;
    }
    return true;
}

/* Seek by time so dropped frames and repeated timestamps do not alter pitch. */
static inline bool mw_rev_sample(const MwRevCurve *curve,float time,float *rpm,float *load)
{
    if(!curve||curve->count<2||curve->count>4096||!isfinite(time)||time<0||!rpm||!load)return false;
    unsigned lo=0,hi=curve->count;
    const MwRevPoint *p=curve->points;
    if(time<p[0].time||time>p[hi-1].time)return false;
    while(lo<hi){
        unsigned mid=lo+(hi-lo)/2;
        if(p[mid].time<=time)lo=mid+1;else hi=mid;
    }
    MwRevPoint a=p[lo-1],b=lo==curve->count?a:p[lo];
    float t=b.time>a.time?(time-a.time)/(b.time-a.time):0;
    *rpm=a.rpm+t*(b.rpm-a.rpm);
    *load=(a.torque+t*(b.torque-a.torque))/100.f;
    return true;
}
#endif
