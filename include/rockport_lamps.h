#ifndef ROCKPORT_LAMPS_H
#define ROCKPORT_LAMPS_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum { LAMP_HEAD, LAMP_HEAD_GLASS, LAMP_TAIL, LAMP_TAIL_GLASS,
       LAMP_BRAKE, LAMP_BRAKE_GLASS, LAMP_COUNT };
typedef struct { uint16_t width,height; } LampSize;
typedef struct { char magic[4]; uint32_t body_crc; LampSize sizes[LAMP_COUNT]; } LampHeader;
_Static_assert(sizeof(LampHeader)==32,"NLT1 header size");

/* Little-endian NLT1 contains only textures referenced by this body's aliases. */
static inline bool lamp_header(LampHeader *out,const void *data,size_t bytes,uint32_t crc)
{
    if(!data || bytes<sizeof(*out))return false;
    memcpy(out,data,sizeof(*out));
    if(memcmp(out->magic,"NLT1",4)||out->body_crc!=crc)return false;
    bytes-=sizeof(*out);
    for(unsigned i=0;i<LAMP_COUNT;i++){
        unsigned w=out->sizes[i].width,h=out->sizes[i].height;
        if(!w&&!h)continue;
        if(w<8||h<8||w>1024||h>1024||(w&(w-1))||(h&(h-1))||4*w*h>bytes)return false;
        bytes-=4*w*h;
    }
    return bytes==0;
}

/* Source material aliases from material_recovery_vehicle.LIGHT_FIELDS. */
static inline unsigned lamp_slot(uint32_t key,bool braking)
{
    switch(key){
    case 0xa7e6ea53:case 0xa532fc46:return LAMP_HEAD;
    case 0x267d188c:case 0xf68ef19f:return LAMP_HEAD_GLASS;
    case 0xd947f346:case 0x02b52399:case 0x3617dcfc:return braking?LAMP_BRAKE:LAMP_TAIL;
    case 0x000bcbbf:case 0x01f40b32:case 0x1d33b7b5:return braking?LAMP_BRAKE_GLASS:LAMP_TAIL_GLASS;
    default:return LAMP_COUNT;
    }
}

enum { LAMP_NORMAL, LAMP_DIM, LAMP_BRIGHT };
static inline unsigned lamp_lighting(unsigned slot,bool active)
{
    if(!active)return LAMP_NORMAL;
    if(slot==LAMP_TAIL)return LAMP_DIM;
    return slot==LAMP_HEAD || slot==LAMP_BRAKE ? LAMP_BRIGHT : LAMP_NORMAL;
}

static inline bool lamp_decelerating(float before,float after,float dt)
{
    return dt>0 && before>0 && before-after>2.0f*dt;
}
#endif
