#include "mw_world_cache.h"
#include <math.h>
#include <string.h>
#include <limits.h>
#include <stdlib.h>
#include "mw_gekko_math.h"
static uint32_t le32(const unsigned char*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint16_t le16(const unsigned char*p){return (uint16_t)(p[0]|(unsigned)p[1]<<8);}
static uint16_t be16(const unsigned char*p){return (uint16_t)((unsigned)p[0]<<8|p[1]);}
int mw_world_cache_instances(const WorldCollisionRuntime*w,MwWorldCacheEntry*out,size_t capacity,size_t*count)
{
    if(!w||!count||(!out&&capacity))return WORLD_COLLISION_INVALID;
    if(!w->ready)return WORLD_COLLISION_NOT_READY;
    /* Snapshot group decisions once, before touching the output. */
    unsigned char enabled[2048]={0};size_t total=0,admitted=0;
    for(uint32_t p=0;p<w->active_count;p++){
        const WorldCollisionLoaded*l=w->active+p;
        const unsigned char*payload=w->arena+l->arena_offset;uint32_t n=le32(payload+4);
        for(uint32_t i=0;i<n;i++){
            if(total==sizeof(enabled)*8)return WORLD_COLLISION_BUDGET;
            const unsigned char*ci=payload+16+(size_t)i*96+32;uint16_t group=be16(ci+24);int use=1;
            if(group&&w->group_active)use=w->group_active(w->group_context,group);
            if(use<0)return WORLD_COLLISION_CORRUPT;
            if(use)enabled[total>>3]|=(unsigned char)(1u<<(total&7));
            total++;admitted+=use!=0;
        }
    }
    *count=admitted;if(admitted>capacity)return WORLD_COLLISION_BUDGET;
    total=admitted=0;
    for(uint32_t p=0;p<w->active_count;p++){
        const WorldCollisionLoaded*l=w->active+p;const WorldCollisionPackageIndex*k=w->packages+l->index;
        const unsigned char*payload=w->arena+l->arena_offset;uint32_t n=le32(payload+4);
        for(uint32_t i=0;i<n;i++,total++)if(enabled[total>>3]&(1u<<(total&7))){
            const unsigned char*r=payload+16+(size_t)i*96,*ci=r+32;
            out[admitted++]=(MwWorldCacheEntry){.instance=ci,.asset=payload+le32(r),.asset_bytes=le32(r+4),
                .source_ci_offset=le32(r+8)-k->source_offset+l->source_offset,
                .source_asset_offset=le32(r+12)-k->source_offset+l->source_offset,
                .source_order=(uint32_t)total,.section_id=l->section,.collision_id=(uint16_t)k->id,
                .asset_index=be16(ci+26),.runtime_flags=le16(r+16),.group_id=be16(ci+24),.instance_index=(uint16_t)i};
        }
    }
    return 0;
}
static uint32_t be32(const unsigned char*p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static float bf(const unsigned char*p){uint32_t u=be32(p);float f;memcpy(&f,&u,4);return f;}
static float f32(float v){volatile float r=v;return r;}
int mw_world_grid_open(const void*raw,size_t bytes,uint32_t*offsets,size_t capacity,MwWorldGrid*out){
    if(!raw||!offsets||!out||bytes<192)return WORLD_COLLISION_INVALID;
    const unsigned char*p=raw;
    if(memcmp(p,"CARPX\0\0\3",8)||memcmp(p+64,"CGcn",4)||memcmp(p+80,"CGrd",4)||
       (be32(p+68)>>24)!=0x40||(be32(p+84)>>24)!=0x40)return WORLD_COLLISION_CORRUPT;
    size_t at=64u+be32(p+76),n=be32(p+68)&0xffffffu,gd=80u+be32(p+92);
    if(at>bytes||n>bytes-at||gd>bytes||36>bytes-gd||be32(p+84)!=0x40000024u)return WORLD_COLLISION_CORRUPT;
    uint32_t rows=be32(p+gd+24),cols=be32(p+gd+28),nodes=be32(p+72);
    float cell=bf(p+gd+16),ox=bf(p+gd),oz=bf(p+gd+8);
    if(!rows||!cols||rows>65535||cols>65535||rows>SIZE_MAX/cols||
       !isfinite(cell)||cell<=0||!isfinite(ox)||!isfinite(oz))return WORLD_COLLISION_CORRUPT;
    size_t cells=(size_t)rows*cols;if(cells>capacity)return WORLD_COLLISION_BUDGET;
    /* Validate before publishing indices. Source node+0 is a serialized null
       dynamic-list pointer. Four static lists have countbytes8..11. */
    size_t cursor=at,end=at+n;
    for(uint32_t i=0;i<nodes;i++){
        if(cursor>end||20>end-cursor)return WORLD_COLLISION_CORRUPT;
        const unsigned char*q=p+cursor;size_t size=20u+4u*(q[8]+q[9]+q[10]+q[11]);
        if(size>end-cursor||be32(q)||be16(q+4)>=cells)return WORLD_COLLISION_CORRUPT;
        for(unsigned k=0;k<4;k++)if((size_t)be16(q+12+2*k)+4u*q[8+k]>size-20)return WORLD_COLLISION_CORRUPT;
        cursor+=size;
    }
    if(cursor!=end)return WORLD_COLLISION_CORRUPT;
    for(size_t i=0;i<cells;i++)offsets[i]=UINT32_MAX;
    cursor=at;
    for(uint32_t i=0;i<nodes;i++){
        const unsigned char*q=p+cursor;unsigned id=be16(q+4);
        if(offsets[id]!=UINT32_MAX)return WORLD_COLLISION_CORRUPT;
        offsets[id]=(uint32_t)cursor;cursor+=20u+4u*(q[8]+q[9]+q[10]+q[11]);
    }
    *out=(MwWorldGrid){p,bytes,offsets,rows,cols,ox,oz,f32(1.0f/cell)};return 0;
}
static uint32_t grid_index(float coordinate,float origin,float inverse,uint32_t count){
    float x=f32(f32(coordinate-origin)*inverse);
    /* Gekko fctiwz then unsigned clamp, including negative/out-of-range. */
    int32_t v=x>=2147483648.0f||x< -2147483648.0f?INT32_MIN:(int32_t)x;
    uint32_t u=(uint32_t)v;if(u>=count)u=u>0x7ffffffeu?0:count-1;return u;
}
static int lookup_compare(const void *left,const void *right){
    const MwWorldCacheLookupSlot *a=left,*b=right;
    if(a->source_id!=b->source_id)return a->source_id<b->source_id?-1:1;
    return a->candidate_index<b->candidate_index?-1:a->candidate_index!=b->candidate_index;
}
int mw_world_cache_lookup_build(const MwWorldCacheEntry *entries,size_t count,
    MwWorldCacheLookupSlot *slots,size_t capacity,MwWorldCacheLookup *out){
    if(!entries||!out||(!slots&&capacity))return WORLD_COLLISION_INVALID;
    if(count>16384||count>capacity)return WORLD_COLLISION_BUDGET;
    for(size_t i=0;i<count;i++)slots[i]=(MwWorldCacheLookupSlot){
        (uint32_t)entries[i].collision_id<<16|entries[i].instance_index,(uint32_t)i};
    if(count)qsort(slots,count,sizeof(*slots),lookup_compare);
    *out=(MwWorldCacheLookup){entries,count,slots,count};return 0;
}
static size_t lookup_find(const MwWorldCacheLookup *lookup,uint32_t id){
    size_t lo=0,hi=lookup->slot_count;
    while(lo<hi){size_t mid=lo+(hi-lo)/2;
        if(lookup->slots[mid].source_id<id)lo=mid+1;else hi=mid;
    }
    if(lo==lookup->slot_count||lookup->slots[lo].source_id!=id)return lookup->candidate_count;
    return lookup->slots[lo].candidate_index;
}
static int grid_instances(const MwWorldGrid*g,const MwWorldCacheEntry*entries,size_t count,
    const MwWorldCacheLookup *lookup,const float c[3],float radius,uint32_t mask,MwWorldCacheEntry*out,size_t capacity,MwWorldCacheList*list){
    if(!g||!g->data||!g->node_offsets||!entries||!c||!list||(!out&&capacity)||
       !isfinite(c[0])||!isfinite(c[1])||!isfinite(c[2])||!isfinite(radius)||radius<0)return WORLD_COLLISION_INVALID;
    if(count>16384)return WORLD_COLLISION_BUDGET;
    uint32_t x0=grid_index(f32(c[0]-radius),g->origin_x,g->inverse_cell_size,g->columns);
    uint32_t z0=grid_index(f32(c[2]-radius),g->origin_z,g->inverse_cell_size,g->rows);
    uint32_t x1=grid_index(f32(c[0]+radius),g->origin_x,g->inverse_cell_size,g->columns);
    uint32_t z1=grid_index(f32(c[2]+radius),g->origin_z,g->inverse_cell_size,g->rows);
    if(x0>x1){uint32_t v=x0;x0=x1;x1=v;}if(z0>z1){uint32_t v=z0;z0=z1;z1=v;}
    if(x1-x0>20)x1=x0;
    if(z1-z0>20)z1=z0;
    /* Counting first keeps budget failure atomic without placing a32KiB index
       array on the3DS stack. Immutable source traversal is repeated in the
       same order to publish the admitted entries only after capacity succeeds. */
    unsigned char seen[2048];size_t found=0;
    for(unsigned pass=0;pass<2;pass++){
    memset(seen,0,sizeof(seen));found=0;
    for(uint32_t x=x0;x<=x1;x++)for(uint32_t z=z0;z<=z1;z++){
        uint32_t off=g->node_offsets[z*g->columns+x];if(off==UINT32_MAX)continue;
        const unsigned char*q=g->data+off,*ids=q+20+be16(q+12);
        for(unsigned i=0;i<q[8];i++){
            uint32_t id=be32(ids+4*i);size_t j=0;
            if(lookup)j=lookup_find(lookup,id);
            else for(;j<count;j++)if(entries[j].collision_id==(id>>16)&&entries[j].instance_index==(id&65535u))break;
            if(j>count)return WORLD_COLLISION_INVALID;
            if(j==count)continue;
            if(lookup&&(((uint32_t)entries[j].collision_id<<16)|entries[j].instance_index)!=id)return WORLD_COLLISION_INVALID;
            const MwWorldCacheEntry*e=entries+j;const unsigned char*ci=e->instance;
            if((e->runtime_flags&mask)||!e->asset||(seen[j>>3]&(1u<<(j&7))))continue;
            seen[j>>3]|=(unsigned char)(1u<<(j&7));
            /* Original CalcPosition uses source world-to-local matrix rows,
               with separate final multiply/subtract (not a generic inverse). */
            float tx=bf(ci+48),ty=bf(ci+52),tz=bf(ci+56);
            float px=f32(fmaf(-tx,bf(ci),-f32(ty*bf(ci+4)))-f32(tz*bf(ci+8)));
            float pz=f32(fmaf(-tx,bf(ci+32),-f32(ty*bf(ci+36)))-f32(tz*bf(ci+40)));
            float r=bf(ci+60);
            if(e->runtime_flags&3){r=fmaxf(r,bf(ci+44));r=fmaxf(r,bf(ci+20));r=fmaxf(r,bf(ci+12));}
            float dx=f32(c[0]-px),dz=f32(c[2]-pz),sum=f32(radius+r);
            if(fmaf(dz,dz,f32(dx*dx))<f32(sum*sum)){
                if(pass)out[found]=entries[j];
                found++;
            }
        }
    }
    if(!pass&&found>capacity){list->count=found;list->original_order=false;return WORLD_COLLISION_BUDGET;}
    }
    *list=(MwWorldCacheList){out,found,true};return 0;
}
int mw_world_grid_instances(const MwWorldGrid *g,const MwWorldCacheEntry *entries,size_t count,
    const float c[3],float radius,uint32_t mask,MwWorldCacheEntry *out,size_t capacity,MwWorldCacheList *list){
    return grid_instances(g,entries,count,NULL,c,radius,mask,out,capacity,list);
}
int mw_world_grid_instances_indexed(const MwWorldGrid *g,const MwWorldCacheLookup *lookup,
    const float c[3],float radius,uint32_t mask,MwWorldCacheEntry *out,size_t capacity,MwWorldCacheList *list){
    if(!lookup||lookup->slot_count!=lookup->candidate_count||(!lookup->slots&&lookup->slot_count))return WORLD_COLLISION_INVALID;
    return grid_instances(g,lookup->candidates,lookup->candidate_count,lookup,c,radius,mask,out,capacity,list);
}
int mw_world_cache_barriers(const MwWorldCacheList*list,const float c[3],float radius,
    uint32_t mask,MwWorldCacheBarrier*out,size_t capacity,size_t*count){
    if(!list||!list->original_order||(!list->entries&&list->count)||!c||!count||(!out&&capacity)||
       !isfinite(radius)||radius<0||!isfinite(c[0])||!isfinite(c[1])||!isfinite(c[2]))return WORLD_COLLISION_INVALID;
    float radius2=f32(radius*radius);if(!isfinite(radius2))return WORLD_COLLISION_INVALID;
    size_t required=0;
    for(unsigned pass=0;pass<2;pass++){
        size_t admitted=0;
        for(size_t ci_index=0;ci_index<list->count;ci_index++){
            const MwWorldCacheEntry*e=list->entries+ci_index;const unsigned char*ci=e->instance,*a=e->asset;
            if(e->runtime_flags&mask)continue;
            if(!ci||!a||e->asset_bytes<16)return WORLD_COLLISION_CORRUPT;
            if((e->runtime_flags&3)||bf(ci)!=1||bf(ci+4)!=0||bf(ci+8)!=0||bf(ci+32)!=0||bf(ci+36)!=0||bf(ci+40)!=1)return WORLD_COLLISION_INVALID;
            unsigned mesh=be16(a+2),walls=be16(a+4),wall_bytes=be16(a+6),materials=a[9];
            if(wall_bytes!=walls*32u||16u+mesh+wall_bytes+4u*materials>e->asset_bytes)return WORLD_COLLISION_CORRUPT;
            float local[3];for(unsigned k=0;k<3;k++)local[k]=f32(c[k]+bf(ci+48+4*k));
            for(unsigned wi=0;wi<walls;wi++){
                const unsigned char*w=a+16+mesh+wi*32u;if(w[13]&mask)continue;
                float ax=bf(w),ay=bf(w+4),az=bf(w+8),bx=bf(w+16),by=bf(w+20),bz=bf(w+24),inverse=bf(w+28);
                float dx=f32(bx-ax),dz=f32(bz-az),t=f32(fmaf(f32(local[0]-ax),dx,f32(f32(local[2]-az)*dz))*f32(inverse*inverse));
                float x,z;
                if(t<0){x=f32(ax-local[0]);z=f32(az-local[2]);}
                else if(t>1){x=f32(bx-local[0]);z=f32(bz-local[2]);}
                else{x=f32(fmaf(t,dx,ax)-local[0]);z=f32(fmaf(t,dz,az)-local[2]);}
                float distance=fmaf(x,x,f32(z*z));
                if(distance>=radius2||f32(local[1]+radius)<=fminf(ay,by)||f32(local[1]-radius)>fmaxf(ay,by))continue;
                if(w[12]>=materials)return WORLD_COLLISION_CORRUPT;
                if(pass){
                    MwWorldCacheBarrier b={0};WorldCollisionBarrier*v=&b.barrier;
                    /* Original OrthoInverse of identitybasis yields -CI T;
                       VU0 transform adds this AFTER the three products. */
                    for(unsigned k=0;k<3;k++){
                        v->endpoint_native[0][k]=f32(bf(w+4*k)-bf(ci+48+4*k));
                        v->endpoint_native[1][k]=f32(bf(w+16+4*k)-bf(ci+48+4*k));
                    }
                    v->inverse_local_length=inverse;v->material_key=be32(a+16+mesh+wall_bytes+4u*w[12]);
                    v->source_ci_offset=e->source_ci_offset;v->source_asset_offset=e->source_asset_offset;
                    v->section_id=e->section_id;v->collision_id=e->collision_id;v->asset_index=e->asset_index;v->wall_index=(uint16_t)wi;
                    v->instance_flags=e->runtime_flags;v->group_id=e->group_id;v->material_index=w[12];v->flags=w[13];b.distance_squared=distance;
                    /* std::upper_bound: equal distances follow earlier CIs
                       and earlier walls, preserving actual source cache order. */
                    size_t lo=0,hi=admitted;while(lo<hi){size_t mid=lo+(hi-lo)/2;if(distance<out[mid].distance_squared)hi=mid;else lo=mid+1;}
                    memmove(out+lo+1,out+lo,(admitted-lo)*sizeof(*out));out[lo]=b;
                }
                admitted++;
            }
        }
        if(!pass){required=admitted;*count=required;if(required>capacity)return WORLD_COLLISION_BUDGET;}
    }
    return 0;
}
static float dot3(const float v[3]){return fmaf(v[2],v[2],f32(f32(v[0]*v[0])+f32(v[1]*v[1])));}
int mw_world_cache_region(const MwWorldCacheRegion*old,const float p[3],float radius,
    bool keep,uint32_t type,MwWorldCacheRegion*out){
    if(!old||!out||!p||!isfinite(radius)||radius<0||!isfinite(p[0])||!isfinite(p[1])||!isfinite(p[2])||type&~0x1cu)return WORLD_COLLISION_INVALID;
    MwWorldCacheRegion n=*old;unsigned mask=type&0x10u;bool inside=false;
    if(old->initialized){
        float d[3];for(unsigned k=0;k<3;k++)d[k]=f32(p[k]-old->region_position[k]);
        float remaining=f32(old->region_radius-radius);
        /* Source CR7.LT extraction: equality refreshes, including radius0. */
        inside=remaining>=0&&dot3(d)<f32(remaining*remaining);
    }
    if(!inside)mask|=type&0xcu;
    if(mask){
        if(mask==type){
            memcpy(n.requested_position,p,12);n.requested_radius=radius;
            float distance=0,d[3];
            if(keep&&old->initialized){for(unsigned k=0;k<3;k++)d[k]=f32(p[k]-old->last_refreshed_position[k]);distance=mw_gekko_sqrt_newton1(dot3(d));}
            if(!keep||!old->initialized||distance>5){
                memcpy(n.region_position,p,12);n.region_radius=f32(radius*1.100000023841858f);
            }else{
                for(unsigned k=0;k<3;k++)d[k]=f32(p[k]-old->last_requested_position[k]);
                float length=mw_gekko_sqrt_newton1(dot3(d)),inverse=length!=0?f32(1.0f/length):0;
                float lead=f32(distance*2.5f);
                for(unsigned k=0;k<3;k++){d[k]=f32(f32(d[k]*inverse)*lead);n.region_position[k]=f32(p[k]+d[k]);}
                n.region_radius=fminf(f32(f32(radius+mw_gekko_sqrt_newton1(dot3(d)))+0.10000000149011612f),25.0f);
            }
        }
        n.initialized=true;
    }
    if(keep){memcpy(n.last_refreshed_position,p,12);memcpy(n.last_requested_position,p,12);n.last_requested_radius=radius;}
    *out=n;return (int)mask;
}
