#include "mw_world_segment_cache.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <limits.h>
#include <string.h>
static float sf(float x){volatile float v=x;return v;}
static unsigned be16(const unsigned char*p){return (unsigned)p[0]*256+p[1];}
static uint32_t be32(const unsigned char*p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static float bf(const unsigned char*p){uint32_t u=be32(p);float x;memcpy(&x,&u,4);return x;}
static float cell_size(const MwWorldGrid*g){
    /* Retain the serialized cell size: reciprocal-of-reciprocal need not
       recover its bits for a general valid source grid. */
    if(g->bytes>=192&&!memcmp(g->data,"CARP",4)){
        size_t at=80u+be32(g->data+92);
        if(at<=g->bytes&&20<=g->bytes-at)return bf(g->data+at+16);
    }
    return sf(1/g->inverse_cell_size);
}
static int32_t trunc32(float x){return !isfinite(x)||x>=2147483648.f||x< -2147483648.f?INT32_MIN:(int32_t)x;}
/* Segment FindNodes truncates the origin-relative coordinate BEFORE scaling. */
static int cell(float x,float origin,float inverse){return trunc32(sf((float)trunc32(sf(x-origin))*inverse));}
static int inside(const MwWorldGrid*g,int x,int z){return x>=0&&z>=0&&(unsigned)x<g->columns&&(unsigned)z<g->rows;}
static uint32_t pointcell(float x,float origin,float inverse,unsigned n){uint32_t v=(uint32_t)trunc32(sf(sf(x-origin)*inverse));return v<n?v:v>0x7ffffffeu?0:n-1;}
static size_t point_nodes(const MwWorldGrid*g,const float*p,uint32_t*nodes){
    uint32_t x0=pointcell(sf(p[0]-1),g->origin_x,g->inverse_cell_size,g->columns),x1=pointcell(sf(p[0]+1),g->origin_x,g->inverse_cell_size,g->columns);
    uint32_t z0=pointcell(sf(p[2]-1),g->origin_z,g->inverse_cell_size,g->rows),z1=pointcell(sf(p[2]+1),g->origin_z,g->inverse_cell_size,g->rows);
    if(x0>x1){uint32_t t=x0;x0=x1;x1=t;}if(z0>z1){uint32_t t=z0;z0=z1;z1=t;}
    if(x1-x0>20)x1=x0;
    if(z1-z0>20)z1=z0;
    size_t n=0;for(uint32_t x=x0;x<=x1;x++)for(uint32_t z=z0;z<=z1;z++){if(n==101)return SIZE_MAX;nodes[n++]=z*g->columns+x;}return n;
}
static size_t segment_nodes(const MwWorldGrid*g,const float*a,const float*b,uint32_t*nodes){
    float ax=a[0],az=a[2],bx=b[0],bz=b[2],dx=sf(bx-ax),dz=sf(bz-az),size=cell_size(g);
    int x=cell(ax,g->origin_x,g->inverse_cell_size),z=cell(az,g->origin_z,g->inverse_cell_size),ex=cell(bx,g->origin_x,g->inverse_cell_size),ez=cell(bz,g->origin_z,g->inverse_cell_size);
    int ai=inside(g,x,z),bi=inside(g,ex,ez);
    if(fabsf(dx)<.05f)dx=.05f;
    if(fabsf(dz)<.05f)dz=.05f;
    if(!ai&&!bi)return 0;
    if(!ai||!bi){
        float vx=ai?dx:-dx,vz=ai?dz:-dz,px=ai?ax:bx,pz=ai?az:bz;
        float edge_x=vx>0?sf(fmaf((float)g->columns,size,g->origin_x)-.1f):sf(g->origin_x+.1f);
        float edge_z=vz>0?sf(fmaf((float)g->rows,size,g->origin_z)-.1f):sf(g->origin_z+.1f);
        float tx=sf(sf(edge_x-px)/vx),tz=sf(sf(edge_z-pz)/vz),cx,cz;
        if(tx<tz){cx=edge_x;cz=fmaf(tx,vz,pz);}else{cx=fmaf(tz,vx,px);cz=edge_z;}
        if(ai){bx=cx;bz=cz;ex=cell(bx,g->origin_x,g->inverse_cell_size);ez=cell(bz,g->origin_z,g->inverse_cell_size);}
        else{ax=cx;az=cz;x=cell(ax,g->origin_x,g->inverse_cell_size);z=cell(az,g->origin_z,g->inverse_cell_size);}
    }
    /* Serialized grid validated by mw_world_grid_open; clipped nodes must be
       checked before indexing, including fctiwz overflow cases. */
    if(!inside(g,x,z)||!inside(g,ex,ez))return 0;
    size_t n=1;nodes[0]=(uint32_t)z*g->columns+(uint32_t)x;
    float length=mw_gekko_sqrt_newton1(fmaf(dx,dx,sf(dz*dz)));
    if(length<=size){if(x!=ex||z!=ez)nodes[n++]=(uint32_t)ez*g->columns+(uint32_t)ex;return n;}
    float ux=sf(dx/length),uz=sf(dz/length),ix=fabsf(ux)>=.0001f?sf(1/ux):10000,iz=fabsf(uz)>=.0001f?sf(1/uz):10000;
    int sx=ux>=0?1:-1,sz=uz>=0?1:-1;
    float nx=sf((sx>0?ceilf(sf(ax*g->inverse_cell_size)):floorf(sf(ax*g->inverse_cell_size)))*size);
    float nz=sf((sz>0?ceilf(sf(az*g->inverse_cell_size)):floorf(sf(az*g->inverse_cell_size)))*size);
    while(x!=ex&&z!=ez){
        float tx=sf(sf(nx-ax)*ix),tz=sf(sf(nz-az)*iz);
        if(tx<tz){ax=nx;az=fmaf(tx,uz,az);x+=sx;nx=sf(ax+sx*size);}
        else{ax=fmaf(tz,ux,ax);az=nz;z+=sz;nz=sf(nz+sz*size);}
        nodes[n++]=(uint32_t)z*g->columns+(uint32_t)x;
        if(n>100)return point_nodes(g,a,nodes);
    }
    while(x!=ex){x+=sx;nodes[n++]=(uint32_t)z*g->columns+(uint32_t)x;if(n>100)return point_nodes(g,a,nodes);}
    while(z!=ez){z+=sz;nodes[n++]=(uint32_t)z*g->columns+(uint32_t)x;if(n>100)return point_nodes(g,a,nodes);}
    return n;
}
static size_t find(const MwWorldCacheLookup*l,uint32_t id){size_t a=0,b=l->slot_count;while(a<b){size_t m=a+(b-a)/2;if(l->slots[m].source_id<id)a=m+1;else b=m;}return a<l->slot_count&&l->slots[a].source_id==id?l->slots[a].candidate_index:l->candidate_count;}
static int admit(const MwWorldCacheEntry*e,const float*a,const float*b){
    const unsigned char*c=e->instance;float t[3]={bf(c+48),bf(c+52),bf(c+56)},p[3],y[3]={0,1,0};
    if(e->runtime_flags&3){
        float x[3]={bf(c),bf(c+4),bf(c+8)},z[3]={bf(c+32),bf(c+36),bf(c+40)};
        y[0]=fmaf(z[1],x[2],-sf(z[2]*x[1]));y[1]=fmaf(z[2],x[0],-sf(z[0]*x[2]));y[2]=fmaf(z[0],x[1],-sf(z[1]*x[0]));
    }
    p[0]=sf(fmaf(-t[0],bf(c),-sf(t[1]*bf(c+4)))-sf(t[2]*bf(c+8)));
    p[1]=sf(fmaf(-t[0],y[0],-sf(t[1]*y[1]))-sf(t[2]*y[2]));
    p[2]=sf(fmaf(-t[0],bf(c+32),-sf(t[1]*bf(c+36)))-sf(t[2]*bf(c+40)));
    float dx=sf(b[0]-a[0]),dz=sf(b[2]-a[2]),length2=fmaf(dx,dx,sf(dz*dz)),inv=length2>0?sf(1/length2):0;
    float t0=sf(fmaf(sf(p[0]-a[0]),dx,sf(sf(p[2]-a[2])*dz))*inv);t0=fmaxf(0,fminf(1,t0));
    float rx=sf(p[0]-fmaf(t0,dx,a[0])),rz=sf(p[2]-fmaf(t0,dz,a[2])),r=bf(c+60);
    if(fmaf(rx,rx,sf(rz*rz))>=sf(r*r))return 0;
    return (e->runtime_flags&3)||(fminf(a[1],b[1])<sf(p[1]+bf(c+20))&&fmaxf(a[1],b[1])>sf(p[1]-bf(c+20)));
}
int mw_world_grid_segment_instances_indexed(const MwWorldGrid*g,const MwWorldCacheLookup*l,const float a[4],const float b[4],uint32_t mask,uint32_t type,MwWorldCacheEntry*out,size_t capacity,MwWorldCacheList*list){
    if(list)list->original_order=false;
    if(!g||!g->data||!g->node_offsets||!g->rows||!g->columns||!l||!a||!b||!list||(!out&&capacity)||!l->candidates||l->slot_count!=l->candidate_count||(!l->slots&&l->slot_count)||type>3)return WORLD_COLLISION_INVALID;
    for(unsigned k=0;k<3;k++)if(!isfinite(a[k])||!isfinite(b[k]))return WORLD_COLLISION_INVALID;
    if(l->candidate_count>16384)return WORLD_COLLISION_BUDGET;
    uint32_t nodes[101];size_t n=segment_nodes(g,a,b,nodes),found=0;unsigned char seen[2048];
    if(n==SIZE_MAX)return WORLD_COLLISION_BUDGET;
    for(unsigned pass=0;pass<2;pass++){
        memset(seen,0,sizeof(seen));found=0;
        for(size_t k=0;k<n;k++){
            if(nodes[k]>=(size_t)g->rows*g->columns)return WORLD_COLLISION_CORRUPT;
            uint32_t off=g->node_offsets[nodes[k]];if(off==UINT32_MAX)continue;
            const unsigned char*q=g->data+off,*ids=q+20+be16(q+12);
            for(unsigned i=0;i<q[8];i++){
                uint32_t id=be32(ids+i*4);size_t j=find(l,id);if(j>l->candidate_count)return WORLD_COLLISION_INVALID;if(j==l->candidate_count)continue;
                const MwWorldCacheEntry*e=l->candidates+j;
                if((((uint32_t)e->collision_id<<16)|e->instance_index)!=id||!e->instance)return WORLD_COLLISION_INVALID;
                if((e->runtime_flags&mask)||!e->asset||(seen[j>>3]&(1u<<(j&7))))continue;
                seen[j>>3]|=(unsigned char)(1u<<(j&7));
                if(admit(e,a,b)){if(pass)out[found]=*e;found++;}
            }
        }
        if(!pass&&found>capacity){list->count=found;list->original_order=false;return WORLD_COLLISION_BUDGET;}
    }
    *list=(MwWorldCacheList){out,found,true};return 0;
}
