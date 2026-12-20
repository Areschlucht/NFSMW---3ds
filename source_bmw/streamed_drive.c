#include "streamed_drive.h"
#include <math.h>
#include <string.h>
bool streamed_drive_surface(const void *context,float x,float z,float reference,float *height,float normal[3])
{
    const StreamedDriveSurface *s=context;
    if(!s||!s->road||!s->collision||!height||!isfinite(reference))return false;
    float viewer[3]={x,reference+1,z},native[3];
    world_collision_viewer_to_native(viewer,s->road->origin,native);
    WorldCollisionContact hit;
    if(world_collision_runtime_ground(s->collision,native,0,&hit)!=1)return false;
    float position[3];world_collision_native_to_viewer(hit.point_native,s->road->origin,position);
    if(fabsf(position[1]-reference)>2)return false;
    if(normal){
        /* The source query's normal has its own Y clamp. The visual plane fit
           uses the actual triangle, rather than treating that as a unit normal. */
        float a[3],b[3],cross[3];
        for(unsigned k=0;k<3;k++){a[k]=hit.triangle_native[1][k]-hit.triangle_native[0][k];b[k]=hit.triangle_native[2][k]-hit.triangle_native[0][k];}
        cross[0]=a[1]*b[2]-a[2]*b[1];cross[1]=a[2]*b[0]-a[0]*b[2];cross[2]=a[0]*b[1]-a[1]*b[0];
        float length=sqrtf(cross[0]*cross[0]+cross[1]*cross[1]+cross[2]*cross[2]);
        if(!(length>0))return false;
        float sign=cross[1]<0?-1:1;for(unsigned k=0;k<3;k++)cross[k]*=sign/length;
        world_collision_native_vector_to_viewer(cross,normal);
    }
    *height=position[1];return true;
}
static int advance(const StreamedDriveSurface *surface,DriveState *car,float *height,DriveInput input,float seconds,bool patrol)
{
    if(!surface||!surface->road||!surface->collision||!surface->collision->ready||!car||!height||!isfinite(*height)||!isfinite(seconds)||seconds<=0||seconds>.1f)return WORLD_COLLISION_INVALID;
    unsigned steps=(unsigned)ceilf(seconds*120);
    DriveState next=*car;
    for(unsigned i=0;i<steps;i++){
        if(!drive_step(&next,input,seconds/steps))return WORLD_COLLISION_INVALID;
        if(next.x==car->x && next.z==car->z){*car=next;continue;}
        /* Integrate at the same rate. For patrols, sweep the entire short
           span once instead of rescanning all loaded walls at 120 Hz. */
        float dx=next.x-car->x,dz=next.z-car->z;
        if(patrol&&i+1<steps&&(i+1)%4&&dx*dx+dz*dz<.5625f)continue;
        float start_view[3]={car->x,*height+.65f,car->z},end_view[3]={next.x,*height+.65f,next.z},a[3],b[3];
        world_collision_viewer_to_native(start_view,surface->road->origin,a);world_collision_viewer_to_native(end_view,surface->road->origin,b);
        WorldCollisionContact hit;int wall=world_collision_runtime_wall(surface->collision,a,b,0,&hit);
        if(wall<0)return wall;
        float y;
        if(wall || !streamed_drive_surface(surface,next.x,next.z,*height,&y,NULL)){
            car->speed=car->lateral_speed=car->yaw_rate=car->drift=0;car->steering=next.steering;return 0;
        }
        *car=next;*height=y;
    }
    return 1;
}

int streamed_drive_step(const StreamedDriveSurface *s,DriveState *car,float *height,DriveInput input,float seconds)
{
    return advance(s,car,height,input,seconds,false);
}
int streamed_patrol_step(void *context,DriveState *car,float *height,DriveInput input,float seconds)
{
    return advance(context,car,height,input,seconds,true);
}
