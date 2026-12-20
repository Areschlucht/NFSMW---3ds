#include "road_map.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define SIDE 512
static float cross(float ax,float ay,float bx,float by) { return ax*by-ay*bx; }
void road_map_free(RoadMap *map)
{ if (map) { free(map->pixels);memset(map,0,sizeof(*map)); } }
bool road_map_init(const RoadWorld *w,RoadMap *out)
{
    if (!out) return false;
    memset(out,0,sizeof(*out));
    if (!w || !w->triangles || !w->count || w->count>20000) return false;
    float lowx=INFINITY,highx=-INFINITY,lowz=INFINITY,highz=-INFINITY;
    for (uint32_t i=0;i<w->count;++i) for (unsigned p=0;p<3;++p) {
        float x=w->triangles[i].p[p][0],z=w->triangles[i].p[p][2];
        if (!isfinite(x) || !isfinite(z) || fabsf(x)>20000 || fabsf(z)>20000) return false;
        lowx=fminf(lowx,x);highx=fmaxf(highx,x);lowz=fminf(lowz,z);highz=fmaxf(highz,z);
    }
    float span=fmaxf(highx-lowx,highz-lowz);
    if (span<.01f) return false;
    RoadMap map={.center_x=(lowx+highx)/2,.center_z=(lowz+highz)/2,.step=span/(SIDE-4)};
    map.pixels=calloc(SIDE*SIDE,1);if (!map.pixels) return false;
    unsigned long budget=12000000;
    for (uint32_t i=0;i<w->count;++i) {
        float x[3],y[3];
        for (unsigned p=0;p<3;++p) {
            x[p]=(map.center_x-w->triangles[i].p[p][0])/map.step+255.5f;
            y[p]=(map.center_z-w->triangles[i].p[p][2])/map.step+255.5f;
        }
        float area=cross(x[1]-x[0],y[1]-y[0],x[2]-x[0],y[2]-y[0]);
        if (fabsf(area)<.00001f) continue;
        int x0=(int)fmaxf(0,floorf(fminf(x[0],fminf(x[1],x[2]))));
        int x1=(int)fminf(SIDE-1,ceilf(fmaxf(x[0],fmaxf(x[1],x[2]))));
        int y0=(int)fmaxf(0,floorf(fminf(y[0],fminf(y[1],y[2]))));
        int y1=(int)fminf(SIDE-1,ceilf(fmaxf(y[0],fmaxf(y[1],y[2]))));
        unsigned long work=(unsigned long)(x1-x0+1)*(unsigned long)(y1-y0+1);
        if (work>budget) { road_map_free(&map);return false; }budget-=work;
        for (int py=y0;py<=y1;++py) for (int px=x0;px<=x1;++px) {
            float a=cross(x[1]-px,y[1]-py,x[2]-px,y[2]-py)/area;
            float b=cross(x[2]-px,y[2]-py,x[0]-px,y[0]-py)/area;
            if (a>=-.00001f && b>=-.00001f && a+b<=1.00001f) map.pixels[py*SIDE+px]=1;
        }
    }
    *out=map;return true;
}
static void pixel(unsigned char *rgb,unsigned w,unsigned h,int x,int y,unsigned r,unsigned g,unsigned b)
{
    if (x<0 || y<0 || (unsigned)x>=w || (unsigned)y>=h) return;
    unsigned char *p=rgb+((unsigned)y*w+(unsigned)x)*3;p[0]=(unsigned char)r;p[1]=(unsigned char)g;p[2]=(unsigned char)b;
}
static void line(unsigned char *rgb,unsigned w,unsigned h,int ax,int ay,int bx,int by)
{
    int dx=abs(bx-ax),sx=ax<bx?1:-1,dy=-abs(by-ay),sy=ay<by?1:-1,error=dx+dy;
    for (;;) {
        pixel(rgb,w,h,ax,ay,255,205,55);
        if (ax==bx && ay==by) break;
        int twice=2*error;if (twice>=dy) { error+=dy;ax+=sx; }if (twice<=dx) { error+=dx;ay+=sy; }
    }
}
bool road_map_render(const RoadMap *map,const RoadWorld *world,const DriveState *car,unsigned char *rgb,unsigned w,unsigned h)
{
    return road_map_render_scaled(map,world,car,rgb,w,h,1);
}
bool road_map_render_scaled(const RoadMap *map,const RoadWorld *world,const DriveState *car,unsigned char *rgb,unsigned w,unsigned h,unsigned scale)
{
    if(scale!=1&&scale!=ROAD_MAP_WIDE)return false;
    if (!map || !map->pixels || !world || !car || !rgb || w<20 || w>320 || h<20 || h>240 ||
        !isfinite(map->step) || map->step<=0 || !isfinite(map->center_x) || !isfinite(map->center_z) || !isfinite(car->x) || !isfinite(car->z) ||
        fabsf(car->x)>20000 || fabsf(car->z)>20000 || !isfinite(car->heading) ||
        !isfinite(world->spawn[0]) || !isfinite(world->spawn[2])) return false;
    float col=(map->center_x-car->x)/map->step+255.5f,row=(map->center_z-car->z)/map->step+255.5f;
    if (fabsf(col)>10000000 || fabsf(row)>10000000) return false;
    int cx=(int)lroundf(col),cy=(int)lroundf(row);
    for (unsigned y=0;y<h;++y) for (unsigned x=0;x<w;++x) {
        int step=(int)scale;
        int px=cx+((int)x-(int)w/2)*step-step/2;
        int py=cy+((int)y-(int)h/2)*step-step/2;
        /* Preserve narrow roads between samples when zooming out. */
        bool road=false;
        for(int j=py;j<py+step&&!road;j++)if((unsigned)j<SIDE)
            for(int i=px;i<px+step;i++)if((unsigned)i<SIDE&&map->pixels[j*SIDE+i]){
                road=true;break;
            }
        bool border=!x || !y || x==w-1 || y==h-1;
        unsigned shade=border?70:road?205:18;pixel(rgb,w,h,(int)x,(int)y,shade,shade,shade);
    }
    float startx=(car->x-world->spawn[0])/(map->step*scale)+w/2,starty=(car->z-world->spawn[2])/(map->step*scale)+h/2;
    if (startx>1 && starty>1 && startx<w-2 && starty<h-2) {
        int x=(int)lroundf(startx),y=(int)lroundf(starty);
        for (int a=-2;a<=2;++a) for (int b=-2;b<=2;++b) pixel(rgb,w,h,x+a,y+b,30,205,240);
    }
    return road_map_player_overlay(car,rgb,w,h);
}
bool road_map_player_overlay(const DriveState *car,unsigned char *rgb,unsigned w,unsigned h)
{
    if(!car||!rgb||w<20||w>320||h<20||h>240||!isfinite(car->heading))return false;
    float s=sinf(car->heading),c=cosf(car->heading);int x=(int)w/2,y=(int)h/2;
    int tx=x-(int)lroundf(s*8),ty=y-(int)lroundf(c*8);
    int ax=x+(int)lroundf(s*4+c*4),ay=y+(int)lroundf(c*4-s*4);
    int bx=x+(int)lroundf(s*4-c*4),by=y+(int)lroundf(c*4+s*4);
    line(rgb,w,h,tx,ty,ax,ay);line(rgb,w,h,ax,ay,bx,by);line(rgb,w,h,bx,by,tx,ty);
    return true;
}
bool road_edge_ahead(const RoadWorld *w,const DriveState *car,float height)
{
    if (!w || !car || !isfinite(car->x) || !isfinite(car->z) || !isfinite(car->heading) ||
        !isfinite(car->speed) || !isfinite(height) || fabsf(car->speed)<.5f) return false;
    float distance=fminf(20,fmaxf(6,fabsf(car->speed)*.8f));
    float direction=car->speed<0?-1:1,s=sinf(car->heading)*direction,c=cosf(car->heading)*direction;
    for (float d=1;d<=distance;d+=1) if (!road_height(w,car->x+s*d,car->z+c*d,height,&height)) return true;
    return false;
}
bool road_map_blit565(const unsigned char *rgb,unsigned width,unsigned height,unsigned char *framebuffer,size_t bytes,unsigned left,unsigned top)
{
    if (!rgb || !framebuffer || bytes<320*240*2 || !width || !height || left>=320 || top>=240 || width>320-left || height>240-top) return false;
    for (unsigned y=0;y<height;++y) for (unsigned x=0;x<width;++x) {
        const unsigned char *source=rgb+(y*width+x)*3;
        uint16_t pixel=(uint16_t)(((source[0]>>3)<<11)|((source[1]>>2)<<5)|(source[2]>>3));
        unsigned offset=((left+x)*240+(239-top-y))*2;
        framebuffer[offset]=(unsigned char)pixel;framebuffer[offset+1]=(unsigned char)(pixel>>8);
    }
    return true;
}

bool live_map_open(LiveMap *out,const unsigned char *data,size_t bytes)
{
    const size_t base=20+128*128+768+512*1024+2048;
    if(!out||!data)return false;
    bool heat=bytes==base+1024+2896&&!memcmp(data,"NMM2",4);
    if(!heat&&(bytes!=base||memcmp(data,"NMM1",4)))return false;
    uint32_t expected,crc=~0u;
    memcpy(&expected,data+4,4);
    for(size_t i=8;i<bytes;i++){
        crc^=data[i];
        for(int j=0;j<8;j++)crc=(crc>>1)^(0xedb88320u&-(crc&1u));
    }
    if(~crc!=expected)return false;
    LiveMap m={.mask=data+20,.palette=data+20+16384,.atlas=data+20+16384+768};
    if(heat){m.flame=data+base;m.heat_profile=m.flame+1024;}
    memcpy(&m.west,data+8,4);memcpy(&m.south,data+12,4);memcpy(&m.width,data+16,4);
    if(!(m.width>1&&m.width<100000&&fabsf(m.west)<100000&&fabsf(m.south)<100000))return false;
    *out=m;return true;
}

/* Source map Y increases southward. Rotate all markers with the same basis
   as the terrain; the screen center is the player's forward-facing arrow. */
unsigned live_map_point(const LiveMapView *v,float east,float north,float *x,float *y)
{
    if(!v||!x||!y)return false;
    float dx=east-v->x,dz=v->y-north;
    float u=dx*v->right+dz*v->forward,w=dz*v->right-dx*v->forward;
    /* FeMinimap::UpdateElementArt, non-pulsing markers. */
    float distance=sqrtf(u*u+w*w)/1024.f;
    if(!(distance<.23f))return 0;
    float scale=distance>.06f?.06f/distance:1;
    *x=76+u*scale;*y=64+w*scale;
    return distance<=.125f?255:(unsigned)((1-(distance-.125f)*9.523809f)*255);
}

bool live_map_render(const LiveMap *m,const RoadWorld *world,const DriveState *car,unsigned scale,
                     LiveMapView *v,unsigned char *rgb,size_t bytes)
{
    if(!m||!m->atlas||!world||!car||!v||!rgb||bytes<152*128*3||
       (scale!=1&&scale!=ROAD_MAP_WIDE)||!isfinite(car->heading))return false;
    float east=world->origin[0]+car->x,north=-world->origin[2]-car->z;
    if(!(fabsf(east)<100000&&fabsf(north)<100000))return false;
    float ppm=1024/(m->width*scale),r=-cosf(car->heading),f=sinf(car->heading);
    *v=(LiveMapView){east,north,r*ppm,f*ppm};
    float cx=(east-m->west)*1024/m->width,cy=1024+(m->south-north)*1024/m->width;
    memset(rgb,0,152*128*3);
    /* Each 128-unit square is stored as a 64 by 128 GameCube texture. */
    for(int y=-64;y<64;y++)for(int x=-64;x<64;x++){
        /* Within the nonnegative atlas, truncation is floor. Check first
           so a negative fractional coordinate never bleeds into row zero. */
        float col=(cx+scale*(r*x-f*y))*.5f,row=cy+scale*(f*x+r*y);
        if(col>=0&&col<512&&row>=0&&row<1024){
            unsigned index=m->atlas[(unsigned)row*512+(unsigned)col];
            memcpy(rgb+((y+64)*152+x+76)*3,m->palette+3*index,3);
        }
    }
    return true;
}

void live_map_actor(const LiveMap *m,const LiveMapView *v,const RoadWorld *world,const DriveState *actor,
                    float player_heading,unsigned role,unsigned char *rgb,size_t bytes)
{
    if(!m||!m->atlas||!world||!actor||!rgb||bytes<152*128*3||role>LIVE_POLICE)return;
    float x,y,angle=player_heading-actor->heading;
    unsigned opacity=live_map_point(v,actor->x+world->origin[0],-actor->z-world->origin[2],&x,&y);
    if(!opacity||!isfinite(angle))return;
    const unsigned char *icon=m->atlas+512*1024+(role==LIVE_POLICE?1024:0);
    float c=cosf(angle),s=sinf(angle);
    int cx=(int)lroundf(x),cy=(int)lroundf(y);
    for(int j=-11;j<=11;j++)for(int i=-11;i<=11;i++){
        int dx=cx+i,dy=cy+j;
        if((unsigned)dx>=152||(unsigned)dy>=128)continue;
        int u=(int)floorf(8+c*i+s*j),w=(int)floorf(8-s*i+c*j);
        if((unsigned)u>=16||(unsigned)w>=16)continue;
        const unsigned char *src=icon+4*(w*16+u);
        unsigned char *dst=rgb+3*(dy*152+dx);
        unsigned a=opacity*src[3]/255;
        for(int channel=0;channel<3;channel++){
            unsigned value=src[channel];
            if(role==LIVE_PLAYER&&channel)value=value*(channel==1?186:94)/255;
            if(role==LIVE_RIVAL&&channel!=1)value=value*(channel==0?175:25)/255;
            dst[channel]=(value*a+dst[channel]*(255-a)+127)/255;
        }
    }
}
