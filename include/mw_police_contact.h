#ifndef MW_POLICE_CONTACT_H
#define MW_POLICE_CONTACT_H
#include "mw_pursuit.h"
#include <math.h>

/* Free-roam approach policy. Keep a bumper gap and match the leading
   vehicle's forward speed. Leave steering and reverse recovery to the AI. */
static inline DriveInput mw_police_follow(const DriveState *car,float height,
    DriveInput input,const MwPursuitCar *traffic,unsigned count)
{
    if(input.throttle<0||car->speed<0||!count)return input;
    float f=sinf(car->heading),c=cosf(car->heading);
    for(unsigned i=0;i<count;i++){
        const DriveState *other=&traffic[i].motion;
        if(!traffic[i].active||fabsf(traffic[i].height-height)>=2.1f)continue;
        float x=other->x-car->x,z=other->z-car->z,ahead=x*f+z*c;
        if(ahead<=0||ahead>100||fabsf(x*c-z*f)>=1.85f)continue;
        float lead=fmaxf(0,other->speed*cosf(other->heading-car->heading));
        float limit=sqrtf(lead*lead+24*fmaxf(0,ahead-5.5f));
        if(car->speed>=limit){
            input.throttle=0;
            input.brake=fmaxf(input.brake,fminf(1,(car->speed-limit)*.5f));
        }
    }
    return input;
}

/* Viewer-space police footprints, using the existing patrol contact dimensions.
   Sweep relative motion on both cars' axes, holding this tick's headings fixed.
   The second body can be an immovable roadblock or the native player body. */
static inline bool mw_police_pair(MwPursuitCar *a,MwPursuitCar *b,
    const DriveState *old_a,const DriveState *old_b,bool fixed)
{
    if(!a->active||!b->active||fabsf(a->height-b->height)>=2.1f)return false;
    DriveState *p=&a->motion,*q=&b->motion;
    float dx=p->x-q->x,dz=p->z-q->z;
    float ox=old_a->x-old_b->x,oz=old_a->z-old_b->z;
    if((dx>5&&ox>5)||(dx< -5&&ox< -5)||(dz>5&&oz>5)||(dz< -5&&oz< -5))return false;
    float s=sinf(p->heading),c=cosf(p->heading),t=sinf(q->heading),d=cosf(q->heading);
    float parallel=fabsf(s*t+c*d),cross=fabsf(c*t-s*d);
    float extent[]={.925f*(1+parallel)+2.2f*cross,2.2f*(1+parallel)+.925f*cross};
    float axes[][2]={{c,-s},{s,c},{d,-t},{t,d}};
    float entry=-INFINITY,exit=1,depth=INFINITY,nx=0,nz=0;
    for(unsigned i=0;i<4;i++){
        float x=axes[i][0],z=axes[i][1],r=extent[i%2];
        float start=x*ox+z*oz,end=x*dx+z*dz,v=end-start;
        if(fabsf(v)<1e-6f){
            if(fabsf(start)>=r)return false;
        }else{
            float near=(-r-start)/v,far=(r-start)/v;
            float first=fminf(near,far);
            exit=fminf(exit,fmaxf(near,far));
            if(first>=0&&first>entry){
                entry=first;
                float sign=v>0?-1.f:1.f;
                nx=x*sign;nz=z*sign;depth=r-end*sign;
            }
            if(exit<0||entry>exit)return false;
        }
        /* Already overlapping, including identical centers: choose a stable
           shortest exit instead of normalizing a zero separation vector. */
        if(entry<0&&r-fabsf(end)<depth){
            float sign=end<0?-1.f:1.f;
            nx=x*sign;nz=z*sign;depth=r-fabsf(end);
        }
    }
    if(!(depth>0))return false;
    float share=fixed?1.f:.5f,shift=(depth+.005f)*share;
    p->x+=shift*nx;p->z+=shift*nz;
    if(!fixed){q->x-=shift*nx;q->z-=shift*nz;}
    float pf=s*nx+c*nz,pr=c*nx-s*nz,qf=t*nx+d*nz,qr=d*nx-t*nz;
    float closing=q->speed*qf+q->lateral_speed*qr-p->speed*pf-p->lateral_speed*pr;
    if(closing>0){
        float impulse=share*closing;
        p->speed+=impulse*pf;p->lateral_speed+=impulse*pr;
        if(!fixed){q->speed-=impulse*qf;q->lateral_speed-=impulse*qr;}
    }
    return true;
}

/* Only cancel travel into the obstacle. A cop driving into a parked player
   must move itself out instead of teleporting the player through scenery. */
static inline bool mw_police_stop(const DriveState *before,const DriveState *car,float height,
    const MwPursuitCar *previous,const MwPursuitCar *cop,float *dx,float *dz)
{
    MwPursuitCar player={.active=true,.height=height,.motion=*car},other=*cop;
    const DriveState *start=previous&&previous->active?&previous->motion:&cop->motion;
    if(!mw_police_pair(&player,&other,before,start,true))return false;
    float x=player.motion.x-car->x,z=player.motion.z-car->z;
    float length=hypotf(x,z);
    if(length<.00001f)return false;
    float fraction=((before->x-car->x)*x+(before->z-car->z)*z)/(length*length);
    if(fraction<=0)return false;
    *dx=x*fminf(1,fraction);*dz=z*fminf(1,fraction);
    return true;
}

static inline void mw_police_resolve_traffic(MwPursuitCar *cars,const MwPursuitCar *old,
    unsigned moving,unsigned total,const DriveState *player,float height,
    MwPursuitCar *traffic,unsigned count)
{
    MwPursuitCar body={.active=true,.height=height};
    if(player)body.motion=*player;
    for(unsigned pass=0;pass<6;pass++){
        bool changed=false;
        for(unsigned i=0;i<moving;i++){
            if(!cars[i].active)continue;
            for(unsigned j=i+1;j<total;j++){
                if(!cars[j].active)continue;
                bool sweep=pass==0&&old&&old[i].active&&old[j].active;
                changed|=mw_police_pair(cars+i,cars+j,
                    sweep?&old[i].motion:&cars[i].motion,
                    sweep?&old[j].motion:&cars[j].motion,j>=moving);
            }
            /* Traffic has already committed its lane cursor. Resolve the
               patrol side only, including crossings between simulation ticks. */
            for(unsigned j=0;j<count;j++){
                const DriveState *start=pass==0&&old&&old[i].active?
                    &old[i].motion:&cars[i].motion;
                changed|=mw_police_pair(cars+i,traffic+j,start,&traffic[j].motion,true);
            }
            if(player)changed|=mw_police_pair(cars+i,&body,&cars[i].motion,player,true);
        }
        if(!changed)break;
    }
}
static inline void mw_police_resolve(MwPursuitCar *cars,const MwPursuitCar *old,
    unsigned moving,unsigned total,const DriveState *player,float height)
{
    mw_police_resolve_traffic(cars,old,moving,total,player,height,NULL,0);
}
#endif
