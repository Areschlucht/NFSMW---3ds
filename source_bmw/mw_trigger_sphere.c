#include "mw_trigger_sphere.h"
#include "mw_gekko_math.h"
#include <math.h>
static float f32(float value){volatile float result=value;return result;}
bool mw_trigger_body_speed(const float v[3],float *out){
    if(!v||!out||!isfinite(v[0])||!isfinite(v[1])||!isfinite(v[2]))return false;
    float square=fmaf(v[2],v[2],f32(f32(v[0]*v[0])+f32(v[1]*v[1])));
    float speed=mw_gekko_sqrt_newton1(square);if(!isfinite(speed))return false;
    *out=speed;return true;
}
bool mw_trigger_sphere_body(const MwTriggerSphereObservation *p,bool *inside){
    if(!p||!inside||!isfinite(p->trigger_radius)||p->trigger_radius<0||
       !isfinite(p->body_radius)||p->body_radius<0||!isfinite(p->source_speed)||
       p->source_speed<0||!isfinite(p->seconds)||p->seconds<0)return false;
    float sum=f32(fmaf(p->source_speed,p->seconds,p->body_radius)+p->trigger_radius);
    float square=f32(sum*sum),delta[3];
    for(unsigned i=0;i<3;i++){
        if(!isfinite(p->trigger_center[i])||!isfinite(p->body_position[i])||
           !isfinite(p->body_velocity[i]))return false;
        float predicted=f32(p->body_position[i]+f32(p->body_velocity[i]*p->seconds));
        delta[i]=f32(p->trigger_center[i]-predicted);
    }
    float distance=fmaf(delta[2],delta[2],f32(f32(delta[0]*delta[0])+f32(delta[1]*delta[1])));
    if(!isfinite(square)||!isfinite(distance))return false;
    *inside=distance<=square;return true;
}
bool mw_trigger_cylinder_body(const MwTriggerSphereObservation *p,float height,bool *inside){
    if(!p||!inside||!isfinite(height)||height<0||!isfinite(p->trigger_radius)||p->trigger_radius<0||
       !isfinite(p->body_radius)||p->body_radius<0||!isfinite(p->source_speed)||
       p->source_speed<0||!isfinite(p->seconds)||p->seconds<0)return false;
    float sum=f32(fmaf(p->source_speed,p->seconds,p->body_radius)+p->trigger_radius);
    float square=f32(sum*sum),predicted[3],delta[3];
    for(unsigned i=0;i<3;i++){
        if(!isfinite(p->trigger_center[i])||!isfinite(p->body_position[i])||
           !isfinite(p->body_velocity[i]))return false;
        predicted[i]=f32(p->body_position[i]+f32(p->body_velocity[i]*p->seconds));
        delta[i]=f32(p->trigger_center[i]-predicted[i]);
    }
    float distance=fmaf(delta[2],delta[2],f32(delta[0]*delta[0]));
    float half=f32(height*.5f),low=f32(p->trigger_center[1]-half),high=f32(p->trigger_center[1]+half);
    float bottom=f32(predicted[1]-p->body_radius),top=f32(predicted[1]+p->body_radius);
    if(!isfinite(square)||!isfinite(distance)||!isfinite(bottom)||!isfinite(top)||!isfinite(low)||!isfinite(high))return false;
    *inside=distance<=square&&top>=low&&bottom<high;return true;
}
